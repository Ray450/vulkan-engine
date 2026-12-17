#ifndef AUDIO_STREAM_H
#define AUDIO_STREAM_H

#include <stdbool.h>
#include <stdint.h>
#include "audio_core.h"

// ============================================================================
// AudioStream (Low-RAM Disk Streaming for Long Music & Ambient Tracks)
//
// Decodes .mp3, .wav, or .flac on the fly via miniaudio's ma_decoder using
// ~64 KB of RAM instead of decoding the entire track into memory.
// ============================================================================

typedef struct AudioStreamDesc {
    const char* filepath;   // Path to .mp3, .wav, or .flac on disk
    uint32_t    sampleRate; // 0 -> 44100 Hz
    uint32_t    channels;   // 0 -> 2 (interleaved stereo)
    float       volume;     // <= 0 -> 1.0f
    bool        loop;
} AudioStreamDesc;

typedef struct AudioStream {
    void*         decoder;      // opaque ma_decoder* (cast only inside audio_stream.cpp)
    uint64_t      cursorFrames;
    uint64_t      totalFrames;  // 0 if unknown/variable
    uint32_t      sampleRate;
    uint32_t      channels;
    float         volume;
    bool          loop;
    bool          playing;
    bool          valid;
    AudioSpinlock lock;
} AudioStream;

// Unified Desc Lifecycle
AudioStream audio_stream_create(const AudioStreamDesc* desc);
void        audio_stream_destroy(AudioStream* stream);

// Playback & Transport Controls (thread-safe via stream->lock)
void        audio_stream_play(AudioStream* stream);
void        audio_stream_pause(AudioStream* stream);
void        audio_stream_stop(AudioStream* stream);       // pauses and rewinds to frame 0
void        audio_stream_seek(AudioStream* stream, float seconds);
void        audio_stream_set_volume(AudioStream* stream, float volume);
void        audio_stream_set_loop(AudioStream* stream, bool loop);

// Inspection
bool        audio_stream_is_valid(const AudioStream* stream);
bool        audio_stream_is_playing(const AudioStream* stream);
float       audio_stream_get_volume(const AudioStream* stream);
bool        audio_stream_get_loop(const AudioStream* stream);
float       audio_stream_position_sec(const AudioStream* stream);
float       audio_stream_duration_sec(const AudioStream* stream);

// Audio-thread stereo renderer (call explicitly inside audio_callback; mix=true adds to outStereo)
void        audio_stream_process(AudioStream* stream, float* outStereo, int numFrames, bool mix);

#endif // AUDIO_STREAM_H
