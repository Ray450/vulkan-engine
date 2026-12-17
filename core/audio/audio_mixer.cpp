#include "audio_mixer.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static inline float clampf(float x, float lo, float hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline float next_white_noise(uint32_t* state) {
    uint32_t x = *state;
    if (x == 0) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return ((float)(x & 0x00FFFFFFu) / (float)0x00800000u) - 1.0f;
}

static inline double poly_blep(double t, double dt) {
    if (dt <= 0.0) return 0.0;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    } else if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

static inline float step_adsr(AudioVoice* v, float dt) {
    switch (v->envState) {
        case AUDIO_ENV_ATTACK: {
            float atk = (v->adsr.attack > 0.0005f) ? v->adsr.attack : 0.0005f;
            v->envTime += dt;
            v->envLevel = v->envTime / atk;
            if (v->envTime >= atk) {
                v->envLevel = 1.0f;
                v->envState = AUDIO_ENV_DECAY;
                v->envTime  = 0.0f;
            }
            break;
        }
        case AUDIO_ENV_DECAY: {
            float dec = (v->adsr.decay > 0.0005f) ? v->adsr.decay : 0.0005f;
            v->envTime += dt;
            float t = v->envTime / dec;
            if (t >= 1.0f) {
                v->envLevel = v->adsr.sustain;
                v->envState = AUDIO_ENV_SUSTAIN;
                v->envTime  = 0.0f;
            } else {
                v->envLevel = 1.0f - t * (1.0f - v->adsr.sustain);
            }
            break;
        }
        case AUDIO_ENV_SUSTAIN:
            v->envLevel = v->adsr.sustain;
            break;
        case AUDIO_ENV_RELEASE: {
            float rel = (v->adsr.release > 0.0005f) ? v->adsr.release : 0.0005f;
            v->envTime += dt;
            float t = v->envTime / rel;
            if (t >= 1.0f) {
                v->envLevel = 0.0f;
                v->envState = AUDIO_ENV_IDLE;
                v->active   = false;
            } else {
                v->envLevel = v->envReleaseStart * (1.0f - t);
            }
            break;
        }
        case AUDIO_ENV_IDLE:
        default:
            v->envLevel = 0.0f;
            v->active   = false;
            break;
    }
    return v->envLevel;
}

// ============================================================================
// Lifecycle (Unified Desc Pattern)
// ============================================================================

AudioMixer audio_mixer_create(const AudioMixerDesc* desc) {
    AudioMixer m;
    memset(&m, 0, sizeof(m));

    m.sampleRate = (desc && desc->sampleRate > 0) ? desc->sampleRate : 44100;

    bool hasAdsr = desc && (desc->adsr.attack > 0.0f || desc->adsr.decay > 0.0f ||
                            desc->adsr.sustain > 0.0f || desc->adsr.release > 0.0f);
    if (hasAdsr) {
        m.defaultAdsr.attack  = (desc->adsr.attack  > 0.001f) ? desc->adsr.attack  : 0.001f;
        m.defaultAdsr.decay   = (desc->adsr.decay   > 0.001f) ? desc->adsr.decay   : 0.001f;
        m.defaultAdsr.sustain = clampf(desc->adsr.sustain, 0.0f, 1.0f);
        m.defaultAdsr.release = (desc->adsr.release > 0.001f) ? desc->adsr.release : 0.001f;
    } else {
        m.defaultAdsr.attack  = 0.01f;
        m.defaultAdsr.decay   = 0.08f;
        m.defaultAdsr.sustain = 0.75f;
        m.defaultAdsr.release = 0.18f;
    }

    if (desc) {
        m.defaultVibrato.rateHz = (desc->vibrato.rateHz > 0.0f) ? desc->vibrato.rateHz : 5.0f;
        m.defaultVibrato.depth  = clampf(desc->vibrato.depth, 0.0f, 0.5f);
        m.defaultTremolo.rateHz = (desc->tremolo.rateHz > 0.0f) ? desc->tremolo.rateHz : 6.0f;
        m.defaultTremolo.depth  = clampf(desc->tremolo.depth, 0.0f, 1.0f);
    } else {
        m.defaultVibrato.rateHz = 5.0f;
        m.defaultTremolo.rateHz = 6.0f;
    }

    m.seedCounter = 0x13579BDFu;
    m.initialized = true;
    return m;
}

void audio_mixer_destroy(AudioMixer* mixer) {
    if (!mixer) return;
    audio_spinlock_lock(&mixer->lock);
    mixer->initialized = false;
    for (int i = 0; i < AUDIO_MIXER_MAX_VOICES; i++) {
        mixer->voices[i].active = false;
    }
    audio_spinlock_unlock(&mixer->lock);
}

// ============================================================================
// Audio Thread Mix Callback
// ============================================================================

void audio_mixer_process(AudioMixer* mixer, float* outStereo, int numFrames) {
    if (!mixer || !mixer->initialized || !outStereo || numFrames <= 0) return;

    const double dtDouble = 1.0 / (double)mixer->sampleRate;
    const float  dtFloat  = (float)dtDouble;

    audio_spinlock_lock(&mixer->lock);

    for (int vi = 0; vi < AUDIO_MIXER_MAX_VOICES; vi++) {
        AudioVoice* v = &mixer->voices[vi];
        if (!v->active) continue;

        float panAngle  = (v->pan + 1.0f) * 0.25f * (float)M_PI;
        float gainLeft  = cosf(panAngle) * v->volume;
        float gainRight = sinf(panAngle) * v->volume;
        if (v->invertRight) gainRight = -gainRight;

        if (v->kind == AUDIO_VOICE_CLIP) {
            if (!v->clip || !v->clip->samples || v->clip->frameCount == 0) {
                v->active = false;
                continue;
            }
            // Equal-power normalization so center pan (0.0) preserves unity clip volume
            float clipGainL = gainLeft  * 1.41421356f;
            float clipGainR = gainRight * 1.41421356f;

            const float* src    = v->clip->samples;
            uint64_t     len    = v->clip->frameCount;
            uint64_t     cursor = v->clipCursor;

            for (int i = 0; i < numFrames; i++) {
                if (cursor >= len) {
                    if (v->loop) {
                        cursor = 0;
                    } else {
                        v->active = false;
                        break;
                    }
                }
                outStereo[i * 2]     += src[cursor * 2]     * clipGainL;
                outStereo[i * 2 + 1] += src[cursor * 2 + 1] * clipGainR;
                cursor++;
            }
            v->clipCursor = cursor;
            continue;
        }

        // Synth voices: Tone / Noise / Sweep
        for (int i = 0; i < numFrames; i++) {
            if (v->holdSamples > 0 && v->sampleIndex >= v->holdSamples &&
                v->envState != AUDIO_ENV_RELEASE && v->envState != AUDIO_ENV_IDLE) {
                v->envReleaseStart = v->envLevel;
                v->envState        = AUDIO_ENV_RELEASE;
                v->envTime         = 0.0f;
            }

            float env = step_adsr(v, dtFloat);
            if (!v->active) break;

            float tremolo = 1.0f;
            if (v->tremolo.depth > 0.0f && v->tremolo.rateHz > 0.0f) {
                float lfo = (float)sin(v->tremoloPhase * 2.0 * M_PI);
                tremolo = 1.0f - (v->tremolo.depth * 0.5f * (lfo + 1.0f));
                v->tremoloPhase += (double)v->tremolo.rateHz * dtDouble;
                if (v->tremoloPhase >= 1.0) v->tremoloPhase -= 1.0;
            }

            float sample = 0.0f;
            if (v->kind == AUDIO_VOICE_NOISE) {
                float white = next_white_noise(&v->rngState);
                if (v->noiseType == AUDIO_NOISE_WHITE) {
                    sample = white;
                } else if (v->noiseType == AUDIO_NOISE_PINK) {
                    v->b0 = 0.99886f * v->b0 + white * 0.0555179f;
                    v->b1 = 0.99332f * v->b1 + white * 0.0750759f;
                    v->b2 = 0.96900f * v->b2 + white * 0.1538520f;
                    v->b3 = 0.86650f * v->b3 + white * 0.3104856f;
                    v->b4 = 0.55000f * v->b4 + white * 0.5329522f;
                    v->b5 = -0.7616f * v->b5 - white * 0.0168980f;
                    sample = (v->b0 + v->b1 + v->b2 + v->b3 + v->b4 + v->b5 + v->b6 + white * 0.5362f) * 0.11f;
                    v->b6 = white * 0.115926f;
                } else {
                    v->brownLast = (v->brownLast + 0.02f * white) / 1.02f;
                    sample = clampf(v->brownLast * 3.5f, -1.0f, 1.0f);
                }
            } else {
                double freq = v->startFreq;
                if (v->kind == AUDIO_VOICE_SWEEP && v->holdSamples > 0) {
                    double frac = (double)v->sampleIndex / (double)v->holdSamples;
                    if (frac > 1.0) frac = 1.0;
                    if (v->startFreq > 1.0 && v->endFreq > 1.0) {
                        freq = v->startFreq * pow(v->endFreq / v->startFreq, frac);
                    } else {
                        freq = v->startFreq + (v->endFreq - v->startFreq) * frac;
                    }
                }

                if (v->vibrato.depth > 0.0f && v->vibrato.rateHz > 0.0f) {
                    double lfo = sin(v->vibratoPhase * 2.0 * M_PI);
                    freq *= (1.0 + (double)v->vibrato.depth * lfo);
                    v->vibratoPhase += (double)v->vibrato.rateHz * dtDouble;
                    if (v->vibratoPhase >= 1.0) v->vibratoPhase -= 1.0;
                }

                double phaseInc = freq * dtDouble;
                double t        = v->phase;

                switch (v->waveform) {
                    case AUDIO_WAVE_SINE:
                        sample = (float)sin(t * 2.0 * M_PI);
                        break;
                    case AUDIO_WAVE_SQUARE: {
                        double sq = (t < 0.5) ? 1.0 : -1.0;
                        sq += poly_blep(t, phaseInc);
                        sq -= poly_blep(fmod(t + 0.5, 1.0), phaseInc);
                        sample = (float)sq;
                        break;
                    }
                    case AUDIO_WAVE_TRIANGLE:
                        sample = (float)(2.0 * fabs(2.0 * t - 1.0) - 1.0);
                        break;
                    case AUDIO_WAVE_SAWTOOTH: {
                        double saw = 2.0 * t - 1.0;
                        saw -= poly_blep(t, phaseInc);
                        sample = (float)saw;
                        break;
                    }
                    default:
                        break;
                }

                v->phase += phaseInc;
                if (v->phase >= 1.0) v->phase -= floor(v->phase);
            }

            float amp = sample * env * tremolo;
            outStereo[i * 2]     += amp * gainLeft;
            outStereo[i * 2 + 1] += amp * gainRight;
            v->sampleIndex++;
        }
    }
    audio_spinlock_unlock(&mixer->lock);

    // Track output peak levels for meters
    float maxL = 0.0f;
    float maxR = 0.0f;
    for (int i = 0; i < numFrames; i++) {
        float al = fabsf(outStereo[i * 2]);
        float ar = fabsf(outStereo[i * 2 + 1]);
        if (al > maxL) maxL = al;
        if (ar > maxR) maxR = ar;
    }
    audio_spinlock_lock(&mixer->lock);
    mixer->peakL = maxL;
    mixer->peakR = maxR;
    audio_spinlock_unlock(&mixer->lock);
}

// ============================================================================
// Playback & Controls
// ============================================================================

static int alloc_voice_slot(AudioMixer* mixer) {
    int oldestOneShot = -1;
    int maxAge = -1;
    for (int i = 0; i < AUDIO_MIXER_MAX_VOICES; i++) {
        if (!mixer->voices[i].active) return i;
        if (!mixer->voices[i].loop && mixer->voices[i].sampleIndex > maxAge) {
            maxAge = mixer->voices[i].sampleIndex;
            oldestOneShot = i;
        }
    }
    return (oldestOneShot >= 0) ? oldestOneShot : 0;
}

static int start_synth_voice(AudioMixer* mixer, AudioVoiceKind kind,
                             double startHz, double endHz, float durationSec,
                             float volume, float pan,
                             AudioWaveform wave, AudioNoiseType noise) {
    if (!mixer || !mixer->initialized) return -1;

    audio_spinlock_lock(&mixer->lock);
    int slot = alloc_voice_slot(mixer);
    AudioVoice* v = &mixer->voices[slot];
    memset(v, 0, sizeof(*v));

    v->kind            = kind;
    v->waveform        = wave;
    v->noiseType       = noise;
    v->startFreq       = (startHz > 1.0) ? startHz : 1.0;
    v->endFreq         = (endHz   > 1.0) ? endHz   : 1.0;
    v->volume          = clampf(volume, 0.0f, 2.0f);
    v->pan             = clampf(pan, -1.0f, 1.0f);
    v->holdSamples     = (durationSec > 0.0f) ? (int)(durationSec * (float)mixer->sampleRate) : 0;
    v->adsr            = mixer->defaultAdsr;
    v->envState        = AUDIO_ENV_ATTACK;
    v->envLevel        = 0.0f;
    v->envReleaseStart = mixer->defaultAdsr.sustain;
    v->vibrato         = mixer->defaultVibrato;
    v->tremolo         = mixer->defaultTremolo;
    v->rngState        = (mixer->seedCounter += 0x9E3779B9u);
    v->active          = true;
    audio_spinlock_unlock(&mixer->lock);

    return slot;
}

int audio_mixer_play_tone(AudioMixer* mixer, float freqHz, float durationSec,
                          float volume, float pan, AudioWaveform wave) {
    return start_synth_voice(mixer, AUDIO_VOICE_TONE, (double)freqHz, (double)freqHz,
                             durationSec, volume, pan, wave, AUDIO_NOISE_WHITE);
}

int audio_mixer_play_noise(AudioMixer* mixer, AudioNoiseType noise, float durationSec,
                           float volume, float pan) {
    return start_synth_voice(mixer, AUDIO_VOICE_NOISE, 440.0, 440.0,
                             durationSec, volume, pan, AUDIO_WAVE_SINE, noise);
}

int audio_mixer_play_sweep(AudioMixer* mixer, float startHz, float endHz, float durationSec,
                           float volume, float pan, AudioWaveform wave) {
    if (durationSec <= 0.0f) durationSec = 0.35f;
    return start_synth_voice(mixer, AUDIO_VOICE_SWEEP, (double)startHz, (double)endHz,
                             durationSec, volume, pan, wave, AUDIO_NOISE_WHITE);
}

int audio_mixer_play_clip(AudioMixer* mixer, const AudioClip* clip,
                          float volume, float pan, bool loop) {
    if (!mixer || !mixer->initialized || !audio_clip_is_valid(clip)) return -1;

    audio_spinlock_lock(&mixer->lock);
    int slot = alloc_voice_slot(mixer);
    AudioVoice* v = &mixer->voices[slot];
    memset(v, 0, sizeof(*v));

    v->kind       = AUDIO_VOICE_CLIP;
    v->clip       = clip;
    v->clipCursor = 0;
    v->volume     = clampf(volume, 0.0f, 2.0f);
    v->pan        = clampf(pan, -1.0f, 1.0f);
    v->loop       = loop;
    v->active     = true;
    audio_spinlock_unlock(&mixer->lock);

    return slot;
}

void audio_mixer_set_voice_pan(AudioMixer* mixer, int voiceId, float pan) {
    if (!mixer || voiceId < 0 || voiceId >= AUDIO_MIXER_MAX_VOICES) return;
    audio_spinlock_lock(&mixer->lock);
    mixer->voices[voiceId].pan = clampf(pan, -1.0f, 1.0f);
    audio_spinlock_unlock(&mixer->lock);
}

void audio_mixer_set_voice_invert_right(AudioMixer* mixer, int voiceId, bool invert) {
    if (!mixer || voiceId < 0 || voiceId >= AUDIO_MIXER_MAX_VOICES) return;
    audio_spinlock_lock(&mixer->lock);
    mixer->voices[voiceId].invertRight = invert;
    audio_spinlock_unlock(&mixer->lock);
}

void audio_mixer_stop_voice(AudioMixer* mixer, int voiceId) {
    if (!mixer || voiceId < 0 || voiceId >= AUDIO_MIXER_MAX_VOICES) return;
    audio_spinlock_lock(&mixer->lock);
    AudioVoice* v = &mixer->voices[voiceId];
    if (v->active) {
        if (v->kind == AUDIO_VOICE_CLIP) {
            v->active = false;
        } else if (v->envState != AUDIO_ENV_RELEASE && v->envState != AUDIO_ENV_IDLE) {
            v->envReleaseStart = v->envLevel;
            v->envState        = AUDIO_ENV_RELEASE;
            v->envTime         = 0.0f;
        }
    }
    audio_spinlock_unlock(&mixer->lock);
}

void audio_mixer_stop_all(AudioMixer* mixer) {
    if (!mixer) return;
    audio_spinlock_lock(&mixer->lock);
    for (int i = 0; i < AUDIO_MIXER_MAX_VOICES; i++) {
        AudioVoice* v = &mixer->voices[i];
        if (!v->active) continue;
        if (v->kind == AUDIO_VOICE_CLIP) {
            v->active = false;
        } else if (v->envState != AUDIO_ENV_RELEASE && v->envState != AUDIO_ENV_IDLE) {
            v->envReleaseStart = v->envLevel;
            v->envState        = AUDIO_ENV_RELEASE;
            v->envTime         = 0.0f;
        }
    }
    audio_spinlock_unlock(&mixer->lock);
}

int audio_mixer_active_count(AudioMixer* mixer) {
    if (!mixer) return 0;
    int count = 0;
    audio_spinlock_lock(&mixer->lock);
    for (int i = 0; i < AUDIO_MIXER_MAX_VOICES; i++) {
        if (mixer->voices[i].active) count++;
    }
    audio_spinlock_unlock(&mixer->lock);
    return count;
}

void audio_mixer_get_peaks(AudioMixer* mixer, float* outPeakL, float* outPeakR) {
    if (!mixer) return;
    audio_spinlock_lock(&mixer->lock);
    if (outPeakL) *outPeakL = mixer->peakL;
    if (outPeakR) *outPeakR = mixer->peakR;
    audio_spinlock_unlock(&mixer->lock);
}

void audio_mixer_set_adsr(AudioMixer* mixer, float attack, float decay, float sustain, float release) {
    if (!mixer) return;
    audio_spinlock_lock(&mixer->lock);
    mixer->defaultAdsr.attack  = (attack  > 0.001f) ? attack  : 0.001f;
    mixer->defaultAdsr.decay   = (decay   > 0.001f) ? decay   : 0.001f;
    mixer->defaultAdsr.sustain = clampf(sustain, 0.0f, 1.0f);
    mixer->defaultAdsr.release = (release > 0.001f) ? release : 0.001f;
    audio_spinlock_unlock(&mixer->lock);
}

void audio_mixer_set_vibrato(AudioMixer* mixer, float rateHz, float depth) {
    if (!mixer) return;
    audio_spinlock_lock(&mixer->lock);
    mixer->defaultVibrato.rateHz = (rateHz > 0.0f) ? rateHz : 0.0f;
    mixer->defaultVibrato.depth  = clampf(depth, 0.0f, 0.5f);
    audio_spinlock_unlock(&mixer->lock);
}

void audio_mixer_set_tremolo(AudioMixer* mixer, float rateHz, float depth) {
    if (!mixer) return;
    audio_spinlock_lock(&mixer->lock);
    mixer->defaultTremolo.rateHz = (rateHz > 0.0f) ? rateHz : 0.0f;
    mixer->defaultTremolo.depth  = clampf(depth, 0.0f, 1.0f);
    audio_spinlock_unlock(&mixer->lock);
}

const char* audio_wave_name(AudioWaveform wave) {
    switch (wave) {
        case AUDIO_WAVE_SINE:     return "Sine";
        case AUDIO_WAVE_SQUARE:   return "Square (PolyBLEP)";
        case AUDIO_WAVE_TRIANGLE: return "Triangle";
        case AUDIO_WAVE_SAWTOOTH: return "Sawtooth (PolyBLEP)";
        default:                  return "Unknown";
    }
}

const char* audio_noise_name(AudioNoiseType noise) {
    switch (noise) {
        case AUDIO_NOISE_WHITE: return "White Noise";
        case AUDIO_NOISE_PINK:  return "Pink Noise";
        case AUDIO_NOISE_BROWN: return "Brown Noise";
        default:                return "Unknown";
    }
}
