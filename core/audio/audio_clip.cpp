#include "audio_clip.h"
#include "../logger.h"
#include "../memory/safe_memory.h"
#include "miniaudio/miniaudio.h"
#include <string.h>

AudioClip audio_clip_create(const AudioClipDesc* desc) {
    AudioClip clip;
    memset(&clip, 0, sizeof(clip));
    if (!desc || !desc->filepath) return clip;

    uint32_t sampleRate = (desc->sampleRate > 0) ? desc->sampleRate : 44100;
    uint32_t channels   = (desc->channels   > 0) ? desc->channels   : 2;

    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, channels, sampleRate);
    ma_decoder decoder;
    if (ma_decoder_init_file(desc->filepath, &cfg, &decoder) != MA_SUCCESS) {
        LOG_ERROR("audio_clip_create: failed to decode '%s'", desc->filepath);
        return clip;
    }

    const uint64_t chunkFrames = 4096;
    uint64_t capacityFrames = 0;
    uint64_t totalFrames    = 0;
    float*   buf            = NULL;

    ma_uint64 hintFrames = 0;
    if (ma_decoder_get_length_in_pcm_frames(&decoder, &hintFrames) == MA_SUCCESS && hintFrames > 0) {
        capacityFrames = hintFrames;
        size_t bytes = (size_t)(capacityFrames * channels) * sizeof(float);
        buf = (float*)safe_malloc(bytes);
    }

    for (;;) {
        if (totalFrames + chunkFrames > capacityFrames) {
            uint64_t newCap = (capacityFrames == 0) ? (chunkFrames * 2) : (capacityFrames * 2);
            if (newCap < totalFrames + chunkFrames) newCap = totalFrames + chunkFrames;
            size_t newBytes = (size_t)(newCap * channels) * sizeof(float);
            float* newBuf = (float*)safe_malloc(newBytes);
            if (buf && totalFrames > 0) {
                size_t copyBytes = (size_t)(totalFrames * channels) * sizeof(float);
                safe_memcpy(newBuf, newBytes, buf, copyBytes);
            }
            safe_free(buf);
            buf = newBuf;
            capacityFrames = newCap;
        }

        ma_uint64 framesRead = 0;
        ma_result res = ma_decoder_read_pcm_frames(
            &decoder, buf + totalFrames * channels, chunkFrames, &framesRead
        );
        totalFrames += framesRead;
        if (framesRead == 0 || (res != MA_SUCCESS && res != MA_AT_END) || res == MA_AT_END) {
            break;
        }
    }

    ma_decoder_uninit(&decoder);

    if (totalFrames == 0) {
        safe_free(buf);
        LOG_WARN("audio_clip_create: '%s' decoded 0 frames", desc->filepath);
        return clip;
    }

    clip.samples    = buf;
    clip.frameCount = totalFrames;
    clip.sampleRate = sampleRate;
    clip.channels   = channels;
    return clip;
}

void audio_clip_destroy(AudioClip* clip) {
    if (!clip) return;
    safe_free(clip->samples);
    memset(clip, 0, sizeof(*clip));
}

bool audio_clip_is_valid(const AudioClip* clip) {
    return (clip != NULL && clip->samples != NULL && clip->frameCount > 0);
}

float audio_clip_duration_sec(const AudioClip* clip) {
    if (!clip || clip->sampleRate == 0) return 0.0f;
    return (float)((double)clip->frameCount / (double)clip->sampleRate);
}
