#define MA_IMPLEMENTATION
#include "audio_core.h"
#include "../logger.h"
#include "miniaudio/miniaudio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ma_device s_device;
static int s_device_initialized = 0;
static int s_atexit_registered  = 0;

static AudioProcessCallback s_processCallback = NULL;
static float s_masterVolume = 1.0f;
static int   s_muted = 0;
static volatile ma_spinlock s_stateLock = 0;
static volatile ma_spinlock s_ringLock  = 0;

//--------------------------------------------------------------------------------------------------
//  Ring buffer — used by the waveform visualizer to read the live mixed output
//--------------------------------------------------------------------------------------------------

typedef struct {
    float buffer[RING_BUFFER_SIZE];
    int writeIndex;
} AudioRingBuffer;

static AudioRingBuffer s_ringBuffer = {{0}, 0};

static void ring_buffer_write(const float* data, int numFrames) {
    ma_spinlock_lock(&s_ringLock);
    int w = s_ringBuffer.writeIndex;
    for (int i = 0; i < numFrames; i++) {
        s_ringBuffer.buffer[w] = data[i];
        w = (w + 1) % RING_BUFFER_SIZE;
    }
    s_ringBuffer.writeIndex = w;
    ma_spinlock_unlock(&s_ringLock);
}

int ring_buffer_read_latest(float* outData, int numSamples) {
    if (!outData || numSamples <= 0) return 0;
    if (numSamples > RING_BUFFER_SIZE) numSamples = RING_BUFFER_SIZE;
    ma_spinlock_lock(&s_ringLock);
    int w = s_ringBuffer.writeIndex;
    for (int i = 0; i < numSamples; i++) {
        int idx = (w - numSamples + i + RING_BUFFER_SIZE) % RING_BUFFER_SIZE;
        outData[i] = s_ringBuffer.buffer[idx];
    }
    ma_spinlock_unlock(&s_ringLock);
    return numSamples;
}

//--------------------------------------------------------------------------------------------------
//  Miniaudio device callback — called by the audio thread every ~5.8ms
//--------------------------------------------------------------------------------------------------

static void device_data_callback(ma_device* pDevice, void* pOutput,
                                  const void* pInput, ma_uint32 frameCount) {
    (void)pInput;

    float* out = (float*)pOutput;
    int n = (int)frameCount;

    int numChannels = pDevice->playback.channels;
    int totalSamples = n * numChannels;

    // Zero the output buffer first
    memset(out, 0, (size_t)totalSamples * sizeof(float));

    // Snapshot callback & master controls under spinlock
    ma_spinlock_lock(&s_stateLock);
    AudioProcessCallback cb = s_processCallback;
    float vol               = s_masterVolume;
    int   muted             = s_muted;
    ma_spinlock_unlock(&s_stateLock);

    // Ask the active audio engine to mix into the buffer
    if (cb) {
        cb(out, n);
    }

    // Apply master volume, mute, and soft-clipping limiter
    if (muted) {
        memset(out, 0, (size_t)totalSamples * sizeof(float));
    } else {
        for (int i = 0; i < totalSamples; i++) {
            float s = out[i] * vol;
            if (s > 0.95f || s < -0.95f) {
                s = tanhf(s);
            }
            out[i] = s;
        }
    }

    // Write the final mixed output to the ring buffer for the visualizer
    // If stereo, mix L+R to mono for the visualizer
    if (numChannels == 2) {
        float mono_out[256];
        int offset = 0;
        while (offset < n) {
            int chunk = n - offset;
            if (chunk > 256) chunk = 256;
            for (int i = 0; i < chunk; i++) {
                int idx = (offset + i) * 2;
                mono_out[i] = 0.5f * (out[idx] + out[idx + 1]);
            }
            ring_buffer_write(mono_out, chunk);
            offset += chunk;
        }
    } else {
        ring_buffer_write(out, n);
    }
}

//--------------------------------------------------------------------------------------------------
//  Public API
//--------------------------------------------------------------------------------------------------

void audio_spinlock_lock(AudioSpinlock* lock) {
    if (lock) ma_spinlock_lock((volatile ma_spinlock*)lock);
}

void audio_spinlock_unlock(AudioSpinlock* lock) {
    if (lock) ma_spinlock_unlock((volatile ma_spinlock*)lock);
}

void audio_set_process_callback(AudioProcessCallback callback) {
    ma_spinlock_lock(&s_stateLock);
    s_processCallback = callback;
    ma_spinlock_unlock(&s_stateLock);
}

void audio_set_master_volume(float volume) {
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 2.0f) volume = 2.0f;
    ma_spinlock_lock(&s_stateLock);
    s_masterVolume = volume;
    ma_spinlock_unlock(&s_stateLock);
}

float audio_get_master_volume(void) {
    ma_spinlock_lock(&s_stateLock);
    float vol = s_masterVolume;
    ma_spinlock_unlock(&s_stateLock);
    return vol;
}

void audio_set_muted(bool muted) {
    ma_spinlock_lock(&s_stateLock);
    s_muted = muted ? 1 : 0;
    ma_spinlock_unlock(&s_stateLock);
}

bool audio_is_muted(void) {
    ma_spinlock_lock(&s_stateLock);
    int m = s_muted;
    ma_spinlock_unlock(&s_stateLock);
    return m != 0;
}

bool audio_core_create(const AudioCoreDesc* desc) {
    if (s_device_initialized) return true;

    uint32_t sampleRate   = (desc && desc->sampleRate > 0)   ? desc->sampleRate   : 44100;
    uint32_t channels     = (desc && desc->channels > 0)     ? desc->channels     : 2;
    uint32_t periodFrames = (desc && desc->periodFrames > 0) ? desc->periodFrames : 256;

    if (desc && desc->masterVolume > 0.0f) {
        audio_set_master_volume(desc->masterVolume);
    }
    if (desc && desc->callback != NULL) {
        audio_set_process_callback(desc->callback);
    }

    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format    = ma_format_f32;
    config.playback.channels  = channels;
    config.sampleRate         = sampleRate;
    config.periodSizeInFrames = periodFrames;
    config.dataCallback       = device_data_callback;

    if (ma_device_init(NULL, &config, &s_device) != MA_SUCCESS) {
        LOG_ERROR("audio_core_create: failed to initialize audio playback device");
        return false;
    }

    if (ma_device_start(&s_device) != MA_SUCCESS) {
        LOG_ERROR("audio_core_create: failed to start audio playback device");
        ma_device_uninit(&s_device);
        return false;
    }

    s_device_initialized = 1;
    if (!s_atexit_registered) {
        atexit(audio_core_destroy);
        s_atexit_registered = 1;
    }
    return true;
}

void audio_core_destroy(void) {
    if (!s_device_initialized) return;
    audio_set_process_callback(NULL);
    ma_device_stop(&s_device);
    ma_device_uninit(&s_device);
    s_device_initialized = 0;
}

