#ifndef AUDIO_CORE_H
#define AUDIO_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Callback fired on the audio thread every ~5.8ms to fill interleaved stereo output.
// `buffer`    — interleaved stereo float samples (numFrames * 2 floats, already zeroed)
// `numFrames` — number of stereo frames to fill (typically 256 at 44100 Hz)
typedef void (*AudioProcessCallback)(float* buffer, int numFrames);

typedef struct AudioCoreDesc {
    uint32_t             sampleRate;   // 0 -> 44100 Hz
    uint32_t             channels;     // 0 -> 2 (interleaved stereo)
    uint32_t             periodFrames; // 0 -> 256
    float                masterVolume; // <= 0 -> 1.0f
    AudioProcessCallback callback;     // optional (can also be changed via audio_set_process_callback)
} AudioCoreDesc;

// Unified Desc Lifecycle (NULL desc uses all defaults; returns false if device init/start fails)
bool  audio_core_create(const AudioCoreDesc* desc);
void  audio_core_destroy(void);

// Swap callback at runtime (thread-safe)
void  audio_set_process_callback(AudioProcessCallback callback);

// Master output controls (thread-safe; soft-limiter prevents harsh clipping)
void  audio_set_master_volume(float volume); // Clamped to [0.0, 2.0], default 1.0
float audio_get_master_volume(void);
void  audio_set_muted(bool muted);
bool  audio_is_muted(void);

// Cross-platform real-time spinlock (backed by miniaudio's ma_spinlock)
typedef volatile uint32_t AudioSpinlock;
void  audio_spinlock_lock(AudioSpinlock* lock);
void  audio_spinlock_unlock(AudioSpinlock* lock);

#define RING_BUFFER_SIZE 4096

// Copies the latest `numSamples` mixed mono audio samples into `outData`.
int   ring_buffer_read_latest(float* outData, int numSamples);

#endif // AUDIO_CORE_H
