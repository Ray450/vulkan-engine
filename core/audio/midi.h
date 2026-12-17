#ifndef MIDI_H
#define MIDI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// 1. Hardware MIDI Input (WinMM on Windows / ALSA RawMIDI on Linux)
// ============================================================================

typedef void (*MidiRawCallback)(uint8_t status, uint8_t data1, uint8_t data2, void* userData);

typedef struct MidiInputDesc {
    MidiRawCallback onMessage;
    void*           userData;
} MidiInputDesc;

bool midi_input_create(const MidiInputDesc* desc);
void midi_input_destroy(void);

// ============================================================================
// 2. Non-Blocking .mid File / Track Sequencer (Unified Desc Pattern)
// ============================================================================

typedef void (*MidiNoteCallback)(int midiNote, float velocity, bool noteOn, void* userData);
typedef void (*MidiProgramCallback)(int program, void* userData);

typedef struct MidiPlayerDesc {
    const char*         filepath;  // .mid file path (NULL -> use data/size or built-in track)
    const uint8_t*      data;      // raw MIDI bytes in memory (NULL -> built-in scale track)
    size_t              size;
    MidiNoteCallback    onNote;    // fires on Note On / Note Off (drives SoundFontVoices or AudioMixer)
    MidiProgramCallback onProgram; // optional: fires on Program Change (0..127)
    void*               userData;
    bool                loop;
} MidiPlayerDesc;

typedef struct MidiPlayer {
    uint8_t*            ownedBuf;         // heap buffer if loaded from filepath (freed on destroy)
    const uint8_t*      trackData;        // points into ownedBuf, user data, or built-in track
    size_t              trackLen;
    size_t              cursor;
    uint8_t             runningStatus;

    uint16_t            ticksPerQuarter;  // from MThd (default 480)
    uint32_t            usPerQuarter;     // tempo in microseconds/quarter (default 500000 = 120 BPM)
    double              accumSec;         // accumulated playback time since last event
    double              nextEventSec;     // delta time in seconds until next event
    bool                hasPendingDelta;

    MidiNoteCallback    onNote;
    MidiProgramCallback onProgram;
    void*               userData;
    bool                loop;
    bool                playing;
    bool                valid;
} MidiPlayer;

MidiPlayer midi_player_create(const MidiPlayerDesc* desc);
void       midi_player_destroy(MidiPlayer* player);
void       midi_player_play(MidiPlayer* player);
void       midi_player_pause(MidiPlayer* player);
void       midi_player_stop(MidiPlayer* player);
void       midi_player_update(MidiPlayer* player, float dtSec);
bool       midi_player_is_playing(const MidiPlayer* player);
bool       midi_player_is_valid(const MidiPlayer* player);

#endif // MIDI_H
