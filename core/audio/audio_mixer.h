#ifndef AUDIO_MIXER_H
#define AUDIO_MIXER_H

#include <stdbool.h>
#include <stdint.h>
#include "audio_core.h"
#include "audio_clip.h"

// ============================================================================
// Unified AudioMixer (Single Voice Pool for Primitives & AudioClips)
//
// Mirrors the graphics GraphicsObject pattern:
//   - Assets (AudioClip) are loaded once and shared.
//   - AudioMixer owns the single 64-voice pool & per-instance AudioSpinlock.
//   - Mixes tones, PolyBLEP waves, noise, sweeps, and clips in one
//     audio_mixer_process() call without global singletons.
//   - SoundFontVoices renders explicitly in audio_callback via
//     sound_font_render_stereo(&sf, out, frames, true).
// ============================================================================

#define AUDIO_MIXER_MAX_VOICES 64

typedef enum AudioWaveform {
    AUDIO_WAVE_SINE = 0,
    AUDIO_WAVE_SQUARE,
    AUDIO_WAVE_TRIANGLE,
    AUDIO_WAVE_SAWTOOTH,
    AUDIO_WAVE_COUNT
} AudioWaveform;

typedef enum AudioNoiseType {
    AUDIO_NOISE_WHITE = 0,
    AUDIO_NOISE_PINK,
    AUDIO_NOISE_BROWN,
    AUDIO_NOISE_COUNT
} AudioNoiseType;

typedef enum AudioVoiceKind {
    AUDIO_VOICE_TONE = 0,
    AUDIO_VOICE_NOISE,
    AUDIO_VOICE_SWEEP,
    AUDIO_VOICE_CLIP
} AudioVoiceKind;

typedef enum AudioEnvState {
    AUDIO_ENV_ATTACK = 0,
    AUDIO_ENV_DECAY,
    AUDIO_ENV_SUSTAIN,
    AUDIO_ENV_RELEASE,
    AUDIO_ENV_IDLE
} AudioEnvState;

typedef struct AudioADSR {
    float attack;   // seconds (e.g. 0.01f)
    float decay;    // seconds (e.g. 0.08f)
    float sustain;  // level 0.0 .. 1.0 (e.g. 0.75f)
    float release;  // seconds (e.g. 0.18f)
} AudioADSR;

typedef struct AudioLFO {
    float rateHz;   // LFO speed in Hz (e.g. 5.0f)
    float depth;    // 0.0 = off; vibrato ~0.03f, tremolo ~0.5f
} AudioLFO;

typedef struct AudioMixerDesc {
    uint32_t         sampleRate; // 0 -> 44100 Hz
    AudioADSR        adsr;       // all 0 -> { 0.01f, 0.08f, 0.75f, 0.18f }
    AudioLFO         vibrato;    // 0 -> off
    AudioLFO         tremolo;    // 0 -> off
} AudioMixerDesc;

typedef struct AudioVoice {
    bool             active;
    bool             loop;
    bool             invertRight; // optional polarity inversion for stereo testing
    AudioVoiceKind   kind;
    AudioWaveform    waveform;
    AudioNoiseType   noiseType;

    // Synth state (tone / noise / sweep)
    double           startFreq;
    double           endFreq;
    double           phase;
    float            volume;
    float            pan;         // -1.0 (left) .. 0.0 (center) .. +1.0 (right)

    int              sampleIndex;
    int              holdSamples; // > 0: auto-release after holdSamples; <= 0: sustain until stop

    AudioADSR        adsr;
    AudioEnvState    envState;
    float            envLevel;
    float            envReleaseStart;
    float            envTime;

    AudioLFO         vibrato;
    double           vibratoPhase;
    AudioLFO         tremolo;
    double           tremoloPhase;

    uint32_t         rngState;
    float            b0, b1, b2, b3, b4, b5, b6;
    float            brownLast;

    // Clip state (when kind == AUDIO_VOICE_CLIP)
    const AudioClip* clip;
    uint64_t         clipCursor;
} AudioVoice;

typedef struct AudioMixer {
    AudioVoice       voices[AUDIO_MIXER_MAX_VOICES];
    uint32_t         sampleRate;
    AudioADSR        defaultAdsr;
    AudioLFO         defaultVibrato;
    AudioLFO         defaultTremolo;
    AudioSpinlock    lock;
    uint32_t         seedCounter;
    float            peakL;
    float            peakR;
    bool             initialized;
} AudioMixer;

// Unified Desc Lifecycle (NULL desc uses all defaults)
AudioMixer audio_mixer_create(const AudioMixerDesc* desc);
void       audio_mixer_destroy(AudioMixer* mixer);

// Audio-thread mix function (call from your AudioProcessCallback)
void       audio_mixer_process(AudioMixer* mixer, float* outStereo, int numFrames);

// Unified Playback (returns voiceId 0..63, or -1 on error)
int  audio_mixer_play_tone(AudioMixer* mixer, float freqHz, float durationSec,
                           float volume, float pan, AudioWaveform wave);
int  audio_mixer_play_noise(AudioMixer* mixer, AudioNoiseType noise, float durationSec,
                            float volume, float pan);
int  audio_mixer_play_sweep(AudioMixer* mixer, float startHz, float endHz, float durationSec,
                            float volume, float pan, AudioWaveform wave);
int  audio_mixer_play_clip(AudioMixer* mixer, const AudioClip* clip,
                           float volume, float pan, bool loop);

// Per-voice & global controls
void audio_mixer_set_voice_pan(AudioMixer* mixer, int voiceId, float pan);
void audio_mixer_set_voice_invert_right(AudioMixer* mixer, int voiceId, bool invert);
void audio_mixer_stop_voice(AudioMixer* mixer, int voiceId);
void audio_mixer_stop_all(AudioMixer* mixer);
int  audio_mixer_active_count(AudioMixer* mixer);
void audio_mixer_get_peaks(AudioMixer* mixer, float* outPeakL, float* outPeakR);

// Default shaper setters (applied to newly triggered synth voices)
void audio_mixer_set_adsr(AudioMixer* mixer, float attack, float decay, float sustain, float release);
void audio_mixer_set_vibrato(AudioMixer* mixer, float rateHz, float depth);
void audio_mixer_set_tremolo(AudioMixer* mixer, float rateHz, float depth);

// Human-readable names
const char* audio_wave_name(AudioWaveform wave);
const char* audio_noise_name(AudioNoiseType noise);

#endif // AUDIO_MIXER_H
