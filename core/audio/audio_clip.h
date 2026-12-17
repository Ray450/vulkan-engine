#ifndef AUDIO_CLIP_H
#define AUDIO_CLIP_H

#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// AudioClip Asset (Decoded WAV / MP3 / FLAC PCM — Pure Asset, Like Texture)
// ============================================================================

typedef struct AudioClipDesc {
    const char* filepath;   // Path to .wav, .mp3, or .flac
    uint32_t    sampleRate; // 0 -> 44100 Hz
    uint32_t    channels;   // 0 -> 2 (interleaved stereo)
} AudioClipDesc;

typedef struct AudioClip {
    float*   samples;       // Interleaved f32 PCM (frameCount * channels floats)
    uint64_t frameCount;
    uint32_t sampleRate;
    uint32_t channels;
} AudioClip;

// Unified Desc Lifecycle
AudioClip audio_clip_create(const AudioClipDesc* desc);
void      audio_clip_destroy(AudioClip* clip);

// Helpers
bool      audio_clip_is_valid(const AudioClip* clip);
float     audio_clip_duration_sec(const AudioClip* clip);

#endif // AUDIO_CLIP_H
