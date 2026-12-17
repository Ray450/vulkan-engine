#ifndef SOUND_FONT_H
#define SOUND_FONT_H

#include <stdbool.h>
#include <stdint.h>
#include "audio_core.h"

typedef struct SoundFontDesc {
    const char* filepath;   // Path to .sf2 file
    int         bank;       // Default 0 (GM)
    int         preset;     // Default 0 (Acoustic Grand Piano)
    uint32_t    sampleRate; // 0 -> 44100 Hz
} SoundFontDesc;

typedef struct SoundFontVoices {
    void*         handle;   // opaque internal tsf* (cast only inside sound_font.cpp)
    int           presetIndex;
    AudioSpinlock lock;
} SoundFontVoices;

// Unified Desc Lifecycle
SoundFontVoices sound_font_create(const SoundFontDesc* desc);
void            sound_font_destroy(SoundFontVoices* voices);

// Preset / Instrument Inspection & Switching
int             sound_font_get_preset_count(const SoundFontVoices* voices);
const char*     sound_font_get_preset_name(const SoundFontVoices* voices, int presetIndex);
void            sound_font_set_preset(SoundFontVoices* voices, int presetIndex);
void            sound_font_set_bank_preset(SoundFontVoices* voices, int bank, int presetNumber);

// Polyphonic Real-Time Playback (MIDI note 0..127, velocity 0.0..1.0)
void            sound_font_note_on(SoundFontVoices* voices, int midiNote, float velocity);
void            sound_font_note_off(SoundFontVoices* voices, int midiNote);
void            sound_font_all_notes_off(SoundFontVoices* voices);

// Audio-thread stereo renderer (call explicitly inside audio_callback; mix=true adds to buffer)
void            sound_font_render_stereo(SoundFontVoices* voices, float* outStereo, int numFrames, bool mix);

#endif // SOUND_FONT_H
