#include "audio_stream.h"
#include "../logger.h"
#include "../memory/safe_memory.h"
#include "miniaudio/miniaudio.h"
#include <string.h>

#define AUDIO_STREAM_CHUNK_FRAMES 256

AudioStream audio_stream_create(const AudioStreamDesc* desc) {
    AudioStream s;
    memset(&s, 0, sizeof(s));
    if (!desc || !desc->filepath) return s;

    uint32_t sampleRate = (desc->sampleRate > 0) ? desc->sampleRate : 44100u;
    uint32_t channels   = (desc->channels   > 0) ? desc->channels   : 2u;
    float    volume     = (desc->volume   > 0.0f) ? desc->volume    : 1.0f;
    if (volume > 2.0f) volume = 2.0f;

    ma_decoder* dec = (ma_decoder*)safe_calloc(1, sizeof(ma_decoder));
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, channels, sampleRate);
    if (ma_decoder_init_file(desc->filepath, &cfg, dec) != MA_SUCCESS) {
        LOG_ERROR("failed to open audio stream '%s'", desc->filepath);
        safe_free(dec);
        return s;
    }

    ma_uint64 totalFrames = 0;
    if (ma_decoder_get_length_in_pcm_frames(dec, &totalFrames) == MA_SUCCESS) {
        s.totalFrames = (uint64_t)totalFrames;
    }

    s.decoder    = (void*)dec;
    s.sampleRate = sampleRate;
    s.channels   = channels;
    s.volume     = volume;
    s.loop       = desc->loop;
    s.playing    = false;
    s.valid      = true;
    return s;
}

void audio_stream_destroy(AudioStream* stream) {
    if (!stream) return;

    audio_spinlock_lock(&stream->lock);
    ma_decoder* dec = (ma_decoder*)stream->decoder;
    stream->decoder = NULL;
    stream->playing = false;
    stream->valid   = false;
    audio_spinlock_unlock(&stream->lock);

    if (dec) {
        ma_decoder_uninit(dec);
        safe_free(dec);
    }
    memset(stream, 0, sizeof(*stream));
}

void audio_stream_play(AudioStream* stream) {
    if (!stream || !stream->valid) return;
    audio_spinlock_lock(&stream->lock);
    stream->playing = true;
    audio_spinlock_unlock(&stream->lock);
}

void audio_stream_pause(AudioStream* stream) {
    if (!stream) return;
    audio_spinlock_lock(&stream->lock);
    stream->playing = false;
    audio_spinlock_unlock(&stream->lock);
}

void audio_stream_stop(AudioStream* stream) {
    if (!stream || !stream->valid) return;
    audio_spinlock_lock(&stream->lock);
    stream->playing = false;
    if (stream->decoder) {
        ma_decoder_seek_to_pcm_frame((ma_decoder*)stream->decoder, 0);
    }
    stream->cursorFrames = 0;
    audio_spinlock_unlock(&stream->lock);
}

void audio_stream_seek(AudioStream* stream, float seconds) {
    if (!stream || !stream->valid || stream->sampleRate == 0) return;
    if (seconds < 0.0f) seconds = 0.0f;

    uint64_t target = (uint64_t)((double)seconds * (double)stream->sampleRate);
    audio_spinlock_lock(&stream->lock);
    if (stream->totalFrames > 0 && target >= stream->totalFrames) {
        target = (stream->totalFrames > 1) ? (stream->totalFrames - 1) : 0;
    }
    if (stream->decoder &&
        ma_decoder_seek_to_pcm_frame((ma_decoder*)stream->decoder, (ma_uint64)target) == MA_SUCCESS) {
        stream->cursorFrames = target;
    }
    audio_spinlock_unlock(&stream->lock);
}

void audio_stream_set_volume(AudioStream* stream, float volume) {
    if (!stream) return;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 2.0f) volume = 2.0f;
    audio_spinlock_lock(&stream->lock);
    stream->volume = volume;
    audio_spinlock_unlock(&stream->lock);
}

void audio_stream_set_loop(AudioStream* stream, bool loop) {
    if (!stream) return;
    audio_spinlock_lock(&stream->lock);
    stream->loop = loop;
    audio_spinlock_unlock(&stream->lock);
}

bool audio_stream_is_valid(const AudioStream* stream) {
    return (stream != NULL && stream->valid && stream->decoder != NULL);
}

bool audio_stream_is_playing(const AudioStream* stream) {
    return (stream != NULL && stream->valid && stream->playing);
}

float audio_stream_get_volume(const AudioStream* stream) {
    return (stream) ? stream->volume : 0.0f;
}

bool audio_stream_get_loop(const AudioStream* stream) {
    return (stream) ? stream->loop : false;
}

float audio_stream_position_sec(const AudioStream* stream) {
    if (!stream || !stream->valid || stream->sampleRate == 0) return 0.0f;
    return (float)((double)stream->cursorFrames / (double)stream->sampleRate);
}

float audio_stream_duration_sec(const AudioStream* stream) {
    if (!stream || !stream->valid || stream->sampleRate == 0) return 0.0f;
    return (float)((double)stream->totalFrames / (double)stream->sampleRate);
}

void audio_stream_process(AudioStream* stream, float* outStereo, int numFrames, bool mix) {
    if (!outStereo || numFrames <= 0) return;
    if (!mix) {
        memset(outStereo, 0, (size_t)numFrames * 2u * sizeof(float));
    }
    if (!stream || !stream->valid) return;

    float tmp[AUDIO_STREAM_CHUNK_FRAMES * 2];

    audio_spinlock_lock(&stream->lock);
    if (!stream->valid || !stream->playing || !stream->decoder) {
        audio_spinlock_unlock(&stream->lock);
        return;
    }

    ma_decoder* dec = (ma_decoder*)stream->decoder;
    float vol       = stream->volume;
    uint32_t ch     = stream->channels;
    int written     = 0;

    while (written < numFrames && stream->playing) {
        int want = numFrames - written;
        if (want > AUDIO_STREAM_CHUNK_FRAMES) want = AUDIO_STREAM_CHUNK_FRAMES;

        ma_uint64 got = 0;
        ma_result res = ma_decoder_read_pcm_frames(dec, tmp, (ma_uint64)want, &got);

        if (got > 0) {
            float* dst = outStereo + written * 2;
            if (ch == 1u) {
                for (int i = 0; i < (int)got; i++) {
                    float sample = tmp[i] * vol;
                    dst[i * 2]     += sample;
                    dst[i * 2 + 1] += sample;
                }
            } else {
                for (int i = 0; i < (int)got; i++) {
                    dst[i * 2]     += tmp[i * 2] * vol;
                    dst[i * 2 + 1] += tmp[i * 2 + 1] * vol;
                }
            }
            stream->cursorFrames += (uint64_t)got;
            written += (int)got;
        }

        if ((int)got < want || res == MA_AT_END) {
            if (stream->loop) {
                if (ma_decoder_seek_to_pcm_frame(dec, 0) == MA_SUCCESS) {
                    stream->cursorFrames = 0;
                    if (got == 0) {
                        // Guard against 0-frame files causing an infinite loop
                        stream->playing = false;
                        break;
                    }
                } else {
                    stream->playing = false;
                    break;
                }
            } else {
                stream->playing = false;
                break;
            }
        }
    }

    audio_spinlock_unlock(&stream->lock);
}
