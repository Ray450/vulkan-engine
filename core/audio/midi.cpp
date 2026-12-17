#include "midi.h"
#include "../logger.h"
#include "../memory/safe_memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ============================================================================
// Built-in Fallback MIDI Track (C4 -> E5 Scale, 480 TPQN, 120 BPM)
// Used when MidiPlayerDesc.filepath == NULL && MidiPlayerDesc.data == NULL.
// ============================================================================

static const uint8_t s_builtinMidiTrack[] = {
    0x00, 0xC0, 0x00,                   // Program Change: Acoustic Grand Piano
    0x00, 0x90, 0x3C, 0x64,             // C4 On
    0x81, 0x60, 0x80, 0x3C, 0x40,       // +192 ticks, C4 Off
    0x00, 0x90, 0x3E, 0x64,             // D4 On
    0x81, 0x60, 0x80, 0x3E, 0x40,       // D4 Off
    0x00, 0x90, 0x40, 0x64,             // E4 On
    0x81, 0x60, 0x80, 0x40, 0x40,       // E4 Off
    0x00, 0x90, 0x41, 0x64,             // F4 On
    0x81, 0x60, 0x80, 0x41, 0x40,       // F4 Off
    0x00, 0x90, 0x43, 0x64,             // G4 On
    0x81, 0x60, 0x80, 0x43, 0x40,       // G4 Off
    0x00, 0x90, 0x45, 0x64,             // A4 On
    0x81, 0x60, 0x80, 0x45, 0x40,       // A4 Off
    0x00, 0x90, 0x47, 0x64,             // B4 On
    0x81, 0x60, 0x80, 0x47, 0x40,       // B4 Off
    0x00, 0x90, 0x48, 0x64,             // C5 On
    0x81, 0x60, 0x80, 0x48, 0x40,       // C5 Off
    0x00, 0x90, 0x4A, 0x64,             // D5 On
    0x81, 0x60, 0x80, 0x4A, 0x40,       // D5 Off
    0x00, 0x90, 0x4C, 0x64,             // E5 On
    0x81, 0x60, 0x80, 0x4C, 0x40,       // E5 Off
    0x00, 0xFF, 0x2F, 0x00              // End of Track
};

// ============================================================================
// Standard MIDI File (SMF) Helpers
// ============================================================================

static uint16_t read_be16(const uint8_t* p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static uint32_t read_be32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static bool read_vlq(const uint8_t* data, size_t len, size_t* pos, uint32_t* outValue) {
    uint32_t value = 0;
    for (int i = 0; i < 4; i++) {
        if (*pos >= len) return false;
        uint8_t byte = data[(*pos)++];
        value = (value << 7) | (uint32_t)(byte & 0x7Fu);
        if ((byte & 0x80u) == 0) {
            *outValue = value;
            return true;
        }
    }
    return false;
}

static double ticks_to_seconds(uint32_t ticks, uint16_t tpqn, uint32_t usPerQuarter) {
    if (tpqn == 0) tpqn = 480;
    double secPerQuarter = (double)usPerQuarter / 1000000.0;
    return ((double)ticks / (double)tpqn) * secPerQuarter;
}

// Parses optional MThd/MTrk wrapper; if absent, treats buffer as raw MTrk event stream.
static bool parse_smf_or_raw(const uint8_t* buf, size_t size,
                             const uint8_t** outTrack, size_t* outTrackLen,
                             uint16_t* outTpqn) {
    if (!buf || size == 0) return false;

    *outTpqn = 480;
    if (size >= 14 && memcmp(buf, "MThd", 4) == 0) {
        uint32_t hdrLen = read_be32(buf + 4);
        if (hdrLen < 6 || 8u + hdrLen > size) {
            LOG_ERROR("midi_player_create: invalid MThd chunk length");
            return false;
        }
        uint16_t division = read_be16(buf + 12);
        if ((division & 0x8000u) == 0 && division > 0) {
            *outTpqn = division;
        }

        size_t offset = 8u + hdrLen;
        while (offset + 8u <= size) {
            uint32_t chunkLen = read_be32(buf + offset + 4);
            if (offset + 8u + chunkLen > size) {
                LOG_ERROR("midi_player_create: truncated MIDI chunk");
                return false;
            }
            if (memcmp(buf + offset, "MTrk", 4) == 0) {
                *outTrack    = buf + offset + 8u;
                *outTrackLen = (size_t)chunkLen;
                return true;
            }
            offset += 8u + chunkLen;
        }
        LOG_ERROR("midi_player_create: no MTrk chunk found in .mid file");
        return false;
    }

    *outTrack    = buf;
    *outTrackLen = size;
    return true;
}

static void midi_player_reset_cursor(MidiPlayer* player) {
    player->cursor          = 0;
    player->runningStatus   = 0;
    player->usPerQuarter    = 500000; // 120 BPM default
    player->accumSec        = 0.0;
    player->nextEventSec    = 0.0;
    player->hasPendingDelta = false;
}

// ============================================================================
// MidiPlayer Public API
// ============================================================================

MidiPlayer midi_player_create(const MidiPlayerDesc* desc) {
    MidiPlayer player;
    memset(&player, 0, sizeof(player));
    player.ticksPerQuarter = 480;
    player.usPerQuarter    = 500000;

    if (desc) {
        player.onNote    = desc->onNote;
        player.onProgram = desc->onProgram;
        player.userData  = desc->userData;
        player.loop      = desc->loop;
    }

    const uint8_t* srcBuf  = NULL;
    size_t         srcSize = 0;

    if (desc && desc->filepath != NULL) {
        FILE* f = fopen(desc->filepath, "rb");
        if (!f) {
            LOG_ERROR("midi_player_create: failed to open '%s'", desc->filepath);
            return player;
        }
        fseek(f, 0, SEEK_END);
        long fileLen = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (fileLen <= 0) {
            fclose(f);
            LOG_ERROR("midi_player_create: '%s' is empty", desc->filepath);
            return player;
        }
        player.ownedBuf = (uint8_t*)safe_malloc((size_t)fileLen);
        size_t bytesRead = fread(player.ownedBuf, 1, (size_t)fileLen, f);
        fclose(f);
        if (bytesRead != (size_t)fileLen) {
            safe_free(player.ownedBuf);
            player.ownedBuf = NULL;
            LOG_ERROR("midi_player_create: failed to read '%s'", desc->filepath);
            return player;
        }
        srcBuf  = player.ownedBuf;
        srcSize = bytesRead;
    } else if (desc && desc->data != NULL && desc->size > 0) {
        srcBuf  = desc->data;
        srcSize = desc->size;
    } else {
        srcBuf  = s_builtinMidiTrack;
        srcSize = sizeof(s_builtinMidiTrack);
    }

    if (!parse_smf_or_raw(srcBuf, srcSize, &player.trackData, &player.trackLen,
                          &player.ticksPerQuarter)) {
        safe_free(player.ownedBuf);
        player.ownedBuf = NULL;
        return player;
    }

    midi_player_reset_cursor(&player);
    player.valid = true;
    return player;
}

void midi_player_destroy(MidiPlayer* player) {
    if (!player) return;
    safe_free(player->ownedBuf);
    memset(player, 0, sizeof(*player));
}

void midi_player_play(MidiPlayer* player) {
    if (!player || !player->valid) return;
    if (player->cursor >= player->trackLen) {
        midi_player_reset_cursor(player);
    }
    player->playing = true;
}

void midi_player_pause(MidiPlayer* player) {
    if (!player) return;
    player->playing = false;
}

void midi_player_stop(MidiPlayer* player) {
    if (!player) return;
    player->playing = false;
    midi_player_reset_cursor(player);
}

bool midi_player_is_playing(const MidiPlayer* player) {
    return (player != NULL && player->valid && player->playing);
}

bool midi_player_is_valid(const MidiPlayer* player) {
    return (player != NULL && player->valid);
}

void midi_player_update(MidiPlayer* player, float dtSec) {
    if (!player || !player->valid || !player->playing || dtSec < 0.0f) return;

    player->accumSec += (double)dtSec;

    // Guard against runaway loops on malformed 0-delta tracks
    int eventsThisStep = 0;
    const int maxEventsPerUpdate = 256;

    while (player->playing && eventsThisStep < maxEventsPerUpdate) {
        if (!player->hasPendingDelta) {
            uint32_t deltaTicks = 0;
            if (!read_vlq(player->trackData, player->trackLen, &player->cursor, &deltaTicks)) {
                if (player->loop) {
                    midi_player_reset_cursor(player);
                    continue;
                }
                player->playing = false;
                break;
            }
            player->nextEventSec    = ticks_to_seconds(deltaTicks, player->ticksPerQuarter, player->usPerQuarter);
            player->hasPendingDelta = true;
        }

        if (player->accumSec < player->nextEventSec) {
            break;
        }
        player->accumSec       -= player->nextEventSec;
        player->hasPendingDelta = false;
        eventsThisStep++;

        if (player->cursor >= player->trackLen) {
            if (player->loop) {
                midi_player_reset_cursor(player);
                continue;
            }
            player->playing = false;
            break;
        }

        uint8_t status = player->trackData[player->cursor];
        if (status & 0x80u) {
            player->cursor++;
            if (status < 0xF0u) {
                player->runningStatus = status;
            }
        } else {
            if (player->runningStatus == 0) {
                LOG_WARN("midi_player_update: missing status byte at offset %zu", player->cursor);
                player->playing = false;
                break;
            }
            status = player->runningStatus;
        }

        uint8_t eventType = status & 0xF0u;
        if (eventType == 0x80u || eventType == 0x90u) {
            if (player->cursor + 2u > player->trackLen) {
                player->playing = false;
                break;
            }
            uint8_t note = player->trackData[player->cursor++];
            uint8_t vel  = player->trackData[player->cursor++];
            bool isOn    = (eventType == 0x90u && vel > 0);
            if (player->onNote) {
                player->onNote((int)note, (float)vel / 127.0f, isOn, player->userData);
            }
        } else if (eventType == 0xA0u || eventType == 0xB0u || eventType == 0xE0u) {
            // Poly pressure, Control Change, Pitch Bend (2 data bytes)
            if (player->cursor + 2u > player->trackLen) {
                player->playing = false;
                break;
            }
            player->cursor += 2u;
        } else if (eventType == 0xC0u) {
            // Program Change (1 data byte)
            if (player->cursor + 1u > player->trackLen) {
                player->playing = false;
                break;
            }
            uint8_t program = player->trackData[player->cursor++];
            if (player->onProgram) {
                player->onProgram((int)program, player->userData);
            }
        } else if (eventType == 0xD0u) {
            // Channel Pressure (1 data byte)
            if (player->cursor + 1u > player->trackLen) {
                player->playing = false;
                break;
            }
            player->cursor += 1u;
        } else if (status == 0xFFu) {
            // Meta Event
            if (player->cursor >= player->trackLen) {
                player->playing = false;
                break;
            }
            uint8_t  metaType = player->trackData[player->cursor++];
            uint32_t metaLen  = 0;
            if (!read_vlq(player->trackData, player->trackLen, &player->cursor, &metaLen) ||
                player->cursor + metaLen > player->trackLen) {
                player->playing = false;
                break;
            }
            if (metaType == 0x2Fu) {
                // End of Track
                if (player->loop) {
                    midi_player_reset_cursor(player);
                    continue;
                }
                player->playing = false;
                break;
            } else if (metaType == 0x51u && metaLen == 3u) {
                // Set Tempo (microseconds per quarter note)
                uint32_t tempo = ((uint32_t)player->trackData[player->cursor] << 16) |
                                 ((uint32_t)player->trackData[player->cursor + 1] << 8) |
                                 (uint32_t)player->trackData[player->cursor + 2];
                if (tempo > 0) player->usPerQuarter = tempo;
            }
            player->cursor += metaLen;
        } else if (status == 0xF0u || status == 0xF7u) {
            // SysEx Event
            uint32_t sysexLen = 0;
            if (!read_vlq(player->trackData, player->trackLen, &player->cursor, &sysexLen) ||
                player->cursor + sysexLen > player->trackLen) {
                player->playing = false;
                break;
            }
            player->cursor += sysexLen;
        } else {
            LOG_WARN("midi_player_update: unsupported status 0x%02X", status);
            player->playing = false;
            break;
        }
    }
}

// ============================================================================
// Hardware MIDI Input (WinMM / ALSA RawMIDI)
// ============================================================================

static bool s_midiInputAtexitRegistered = false;

#ifdef _WIN32
#include <windows.h>
#include <mmeapi.h>

static HMIDIIN         s_midiIn       = NULL;
static MidiRawCallback s_midiCallback = NULL;
static void*           s_midiUserData = NULL;

static void CALLBACK MidiInProc(HMIDIIN hMidiIn, UINT wMsg, DWORD_PTR dwInstance,
                                DWORD_PTR dwParam1, DWORD_PTR dwParam2) {
    (void)hMidiIn; (void)dwInstance; (void)dwParam2;
    if (wMsg == MIM_DATA && s_midiCallback) {
        uint8_t status = (uint8_t)(dwParam1 & 0xFFu);
        uint8_t data1  = (uint8_t)((dwParam1 >> 8) & 0xFFu);
        uint8_t data2  = (uint8_t)((dwParam1 >> 16) & 0xFFu);
        s_midiCallback(status, data1, data2, s_midiUserData);
    }
}

bool midi_input_create(const MidiInputDesc* desc) {
    if (!desc || !desc->onMessage) return false;
    midi_input_destroy();

    s_midiCallback = desc->onMessage;
    s_midiUserData = desc->userData;

    if (midiInGetNumDevs() == 0) {
        LOG_WARN("midi_input_create: no MIDI input devices found");
        return false;
    }

    if (midiInOpen(&s_midiIn, 0, (DWORD_PTR)MidiInProc, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
        LOG_ERROR("midi_input_create: failed to open MIDI input device");
        s_midiIn = NULL;
        return false;
    }

    midiInStart(s_midiIn);
    if (!s_midiInputAtexitRegistered) {
        atexit(midi_input_destroy);
        s_midiInputAtexitRegistered = true;
    }
    LOG_INFO("MIDI input device opened");
    return true;
}

void midi_input_destroy(void) {
    if (s_midiIn) {
        midiInStop(s_midiIn);
        midiInClose(s_midiIn);
        s_midiIn = NULL;
    }
    s_midiCallback = NULL;
    s_midiUserData = NULL;
}

#else
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <unistd.h>

static snd_rawmidi_t*  s_midiIn       = NULL;
static MidiRawCallback s_midiCallback = NULL;
static void*           s_midiUserData = NULL;
static pthread_t       s_midiThread;
static volatile bool   s_midiRunning  = false;

static void* midi_thread_func(void* arg) {
    (void)arg;
    uint8_t buffer = 0;
    uint8_t msg[3] = {0, 0, 0};
    int bytesRead  = 0;

    while (s_midiRunning) {
        int err = (int)snd_rawmidi_read(s_midiIn, &buffer, 1);
        if (err == -EAGAIN) {
            usleep(1000);
            continue;
        }
        if (err <= 0) break;

        if (buffer & 0x80u) {
            msg[0] = buffer;
            bytesRead = 1;
        } else if (bytesRead > 0) {
            msg[bytesRead++] = buffer;
            if (bytesRead == 3) {
                if (s_midiCallback) {
                    s_midiCallback(msg[0], msg[1], msg[2], s_midiUserData);
                }
                bytesRead = 0;
            }
        }
    }
    return NULL;
}

bool midi_input_create(const MidiInputDesc* desc) {
    if (!desc || !desc->onMessage) return false;
    midi_input_destroy();

    s_midiCallback = desc->onMessage;
    s_midiUserData = desc->userData;

    if (snd_rawmidi_open(&s_midiIn, NULL, "virtual", SND_RAWMIDI_NONBLOCK) < 0) {
        if (snd_rawmidi_open(&s_midiIn, NULL, "default", SND_RAWMIDI_NONBLOCK) < 0) {
            LOG_WARN("midi_input_create: no ALSA MIDI input device available");
            s_midiIn = NULL;
            return false;
        }
    }

    s_midiRunning = true;
    if (pthread_create(&s_midiThread, NULL, midi_thread_func, NULL) != 0) {
        LOG_ERROR("midi_input_create: failed to create ALSA MIDI thread");
        s_midiRunning = false;
        snd_rawmidi_close(s_midiIn);
        s_midiIn = NULL;
        return false;
    }

    if (!s_midiInputAtexitRegistered) {
        atexit(midi_input_destroy);
        s_midiInputAtexitRegistered = true;
    }
    LOG_INFO("ALSA MIDI input device opened");
    return true;
}

void midi_input_destroy(void) {
    if (s_midiRunning) {
        s_midiRunning = false;
        pthread_join(s_midiThread, NULL);
    }
    if (s_midiIn) {
        snd_rawmidi_close(s_midiIn);
        s_midiIn = NULL;
    }
    s_midiCallback = NULL;
    s_midiUserData = NULL;
}
#endif
