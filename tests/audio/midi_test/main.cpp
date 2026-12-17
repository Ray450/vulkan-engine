#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

#include "terminal_input.h"
#include "../../../core/audio/audio_core.h"
#include "../../../core/audio/audio_mixer.h"
#include "../../../core/audio/midi.h"
#include "../../../core/logger.h"

static AudioMixer    g_mixer;
static MidiPlayer    g_midi;
static AudioWaveform g_wave = AUDIO_WAVE_TRIANGLE;
static int           g_noteVoices[128];

static void audio_callback(float* outStereo, int numFrames) {
    audio_mixer_process(&g_mixer, outStereo, numFrames);
}

static void on_midi_note(int midiNote, float velocity, bool noteOn, void* userData) {
    (void)userData;
    if (midiNote < 0 || midiNote >= 128) return;

    if (noteOn) {
        if (g_noteVoices[midiNote] >= 0) {
            audio_mixer_stop_voice(&g_mixer, g_noteVoices[midiNote]);
        }
        float freq = 440.0f * powf(2.0f, ((float)midiNote - 69.0f) / 12.0f);
        float vol  = 0.25f * velocity;
        g_noteVoices[midiNote] = audio_mixer_play_tone(&g_mixer, freq, 0.0f, vol, 0.0f, g_wave);
    } else {
        if (g_noteVoices[midiNote] >= 0) {
            audio_mixer_stop_voice(&g_mixer, g_noteVoices[midiNote]);
            g_noteVoices[midiNote] = -1;
        }
    }
}

static void load_track(const char* filepath, const char* label, bool loop, bool autoPlay) {
    audio_mixer_stop_all(&g_mixer);
    for (int i = 0; i < 128; i++) g_noteVoices[i] = -1;
    midi_player_destroy(&g_midi);

    MidiPlayerDesc desc = {0};
    desc.filepath = filepath; // NULL -> built-in fallback track
    desc.onNote   = on_midi_note;
    desc.loop     = loop;

    g_midi = midi_player_create(&desc);
    if (midi_player_is_valid(&g_midi)) {
        if (autoPlay) {
            midi_player_play(&g_midi);
            printf("-> Playing track: %s (waveform: %s, loop: %s)\n",
                   label, audio_wave_name(g_wave), loop ? "ON" : "OFF");
        } else {
            printf("-> Loaded track: %s (press [SPACE] to play)\n", label);
        }
    } else {
        printf("-> Failed to load track: %s\n", label);
    }
    fflush(stdout);
}

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
#endif
}

int main(int argc, char** argv) {
    const char* customMid = (argc >= 2) ? argv[1] : NULL;
    for (int i = 0; i < 128; i++) g_noteVoices[i] = -1;

    LOG_INFO("MIDI Sequencer Test starting...");

    AudioCoreDesc coreDesc = {0};
    if (!audio_core_create(&coreDesc)) return 1;

    AudioMixerDesc mixerDesc = {0};
    mixerDesc.adsr = { 0.008f, 0.08f, 0.70f, 0.16f };
    g_mixer = audio_mixer_create(&mixerDesc);
    audio_set_process_callback(audio_callback);

    terminal_input_create();

    bool loop = false;
    printf("\n=== MIDI SEQUENCER TEST (AudioMixer Synth) ===\n");
    printf("Controls:\n");
    printf("  [1]       : Play built-in track (no .mid file needed)\n");
    if (customMid) {
        printf("  [2]       : Play CLI file (%s)\n", customMid);
    }
    printf("  [W]       : Cycle waveform (Sine / Square / Triangle / Saw)\n");
    printf("  [SPACE]   : Pause / Resume\n");
    printf("  [R]       : Restart track\n");
    printf("  [L]       : Toggle loop\n");
    printf("  [Q / ESC] : Quit\n\n");

    if (customMid) {
        load_track(customMid, customMid, loop, false);
    } else {
        load_track(NULL, "Built-in Track", loop, false);
    }

    const float dtSec = 0.005f;
    bool running = true;
    while (running && !terminal_input_should_quit()) {
        midi_player_update(&g_midi, dtSec);

        int ch = terminal_input_read_key();
        if (ch == 'q' || ch == 'Q' || ch == 27) {
            running = false;
        } else if (ch == '1') {
            load_track(NULL, "Built-in Track", loop, true);
        } else if (ch == '2' && customMid) {
            load_track(customMid, customMid, loop, true);
        } else if (ch == 'w' || ch == 'W') {
            g_wave = (AudioWaveform)((g_wave + 1) % AUDIO_WAVE_COUNT);
            printf("-> Waveform: %s\n", audio_wave_name(g_wave));
            fflush(stdout);
        } else if (ch == ' ') {
            if (midi_player_is_playing(&g_midi)) {
                midi_player_pause(&g_midi);
                audio_mixer_stop_all(&g_mixer);
                printf("-> Paused\n");
            } else {
                midi_player_play(&g_midi);
                printf("-> Resumed\n");
            }
            fflush(stdout);
        } else if (ch == 'r' || ch == 'R') {
            audio_mixer_stop_all(&g_mixer);
            midi_player_stop(&g_midi);
            midi_player_play(&g_midi);
            printf("-> Restarted\n");
            fflush(stdout);
        } else if (ch == 'l' || ch == 'L') {
            loop = !loop;
            g_midi.loop = loop;
            printf("-> Loop: %s\n", loop ? "ON" : "OFF");
            fflush(stdout);
        }

        sleep_ms(5);
    }

    terminal_input_destroy();
    audio_core_destroy();
    midi_player_destroy(&g_midi);
    audio_mixer_destroy(&g_mixer);
    return 0;
}
