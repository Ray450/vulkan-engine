#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>

#include "terminal_input.h"
#include "../../../core/audio/audio_core.h"
#include "../../../core/audio/audio_mixer.h"
#include "../../../core/logger.h"

static AudioMixer g_mixer;

static void audio_callback(float* outStereo, int numFrames) {
    audio_mixer_process(&g_mixer, outStereo, numFrames);
}

typedef struct {
    const char* name;
    float a, d, s, r;
    float holdSec;
} EnvPreset;

static const EnvPreset ENV_PRESETS[] = {
    { "Pluck (snappy)",   0.005f, 0.08f, 0.25f, 0.15f, 0.20f },
    { "Sustained (tone)", 0.015f, 0.08f, 0.80f, 0.20f, 0.50f },
    { "Pad (slow swell)", 0.250f, 0.20f, 0.70f, 0.60f, 0.90f },
};
static const int NUM_ENV_PRESETS = (int)(sizeof(ENV_PRESETS) / sizeof(ENV_PRESETS[0]));

static void print_status(float freqHz, float pan, int envIdx, bool vibratoOn, bool tremoloOn) {
    const char* panLabel = (pan < -0.25f) ? "LEFT" : ((pan > 0.25f) ? "RIGHT" : "CENTER");
    printf("  [State] Freq: %.1f Hz | Pan: %+.2f (%s) | ADSR: %s | Vib: %s | Trem: %s | Vol: %.0f%%\n",
           freqHz, pan, panLabel, ENV_PRESETS[envIdx].name,
           vibratoOn ? "ON" : "OFF", tremoloOn ? "ON" : "OFF",
           audio_get_master_volume() * 100.0f);
    fflush(stdout);
}

int main(void) {
    LOG_INFO("Audio Primitives Testbench starting...");

    // 1. Initialize AudioCore first
    AudioCoreDesc coreDesc = {0};
    if (!audio_core_create(&coreDesc)) return 1;

    float freqHz    = 440.0f;
    float pan       = 0.0f;
    int   envIdx    = 1;
    bool  vibratoOn = false;
    bool  tremoloOn = false;

    // 2. Create AudioMixer from Desc and attach callback
    AudioMixerDesc mixerDesc = {0};
    mixerDesc.adsr.attack  = ENV_PRESETS[envIdx].a;
    mixerDesc.adsr.decay   = ENV_PRESETS[envIdx].d;
    mixerDesc.adsr.sustain = ENV_PRESETS[envIdx].s;
    mixerDesc.adsr.release = ENV_PRESETS[envIdx].r;
    g_mixer = audio_mixer_create(&mixerDesc);
    audio_set_process_callback(audio_callback);

    terminal_input_create();

    printf("\n=== AUDIO PRIMITIVES TEST ===\n");
    printf("Generators:\n");
    printf("  [1] Sine Tone        [2] Square (PolyBLEP)  [3] Triangle      [4] Sawtooth (PolyBLEP)\n");
    printf("  [5] White Noise      [6] Pink Noise         [7] Brown Noise\n");
    printf("  [8] Sweep Up (200->1200 Hz)                 [9] Sweep Down (1200->150 Hz)\n");
    printf("Shapers & Controls:\n");
    printf("  [- / =] Frequency down/up (Hz)     [ [ / ] ] Stereo Pan L/C/R\n");
    printf("  [E]     Cycle ADSR envelope        [V] Toggle Vibrato LFO   [T] Toggle Tremolo LFO\n");
    printf("  [M]     Mute/Unmute                [SPACE] Stop all voices  [Q / ESC] Quit\n\n");
    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);

    bool running = true;
    while (running && !terminal_input_should_quit()) {
        int ch = terminal_input_read_key();
        if (ch != -1) {
            float dur = ENV_PRESETS[envIdx].holdSec;
            switch (ch) {
                case 'q': case 'Q': case 27:
                    running = false;
                    break;
                case '1':
                    audio_mixer_play_tone(&g_mixer, freqHz, dur, 0.35f, pan, AUDIO_WAVE_SINE);
                    printf("-> Tone: %s @ %.1f Hz (pan %+.2f)\n", audio_wave_name(AUDIO_WAVE_SINE), freqHz, pan);
                    break;
                case '2':
                    audio_mixer_play_tone(&g_mixer, freqHz, dur, 0.28f, pan, AUDIO_WAVE_SQUARE);
                    printf("-> Tone: %s @ %.1f Hz (pan %+.2f)\n", audio_wave_name(AUDIO_WAVE_SQUARE), freqHz, pan);
                    break;
                case '3':
                    audio_mixer_play_tone(&g_mixer, freqHz, dur, 0.35f, pan, AUDIO_WAVE_TRIANGLE);
                    printf("-> Tone: %s @ %.1f Hz (pan %+.2f)\n", audio_wave_name(AUDIO_WAVE_TRIANGLE), freqHz, pan);
                    break;
                case '4':
                    audio_mixer_play_tone(&g_mixer, freqHz, dur, 0.28f, pan, AUDIO_WAVE_SAWTOOTH);
                    printf("-> Tone: %s @ %.1f Hz (pan %+.2f)\n", audio_wave_name(AUDIO_WAVE_SAWTOOTH), freqHz, pan);
                    break;
                case '5':
                    audio_mixer_play_noise(&g_mixer, AUDIO_NOISE_WHITE, dur, 0.25f, pan);
                    printf("-> Noise: %s (pan %+.2f)\n", audio_noise_name(AUDIO_NOISE_WHITE), pan);
                    break;
                case '6':
                    audio_mixer_play_noise(&g_mixer, AUDIO_NOISE_PINK, dur, 0.35f, pan);
                    printf("-> Noise: %s (pan %+.2f)\n", audio_noise_name(AUDIO_NOISE_PINK), pan);
                    break;
                case '7':
                    audio_mixer_play_noise(&g_mixer, AUDIO_NOISE_BROWN, dur, 0.40f, pan);
                    printf("-> Noise: %s (pan %+.2f)\n", audio_noise_name(AUDIO_NOISE_BROWN), pan);
                    break;
                case '8':
                    audio_mixer_play_sweep(&g_mixer, 200.0f, 1200.0f, 0.35f, 0.30f, pan, AUDIO_WAVE_SINE);
                    printf("-> Sweep Up: 200 -> 1200 Hz (0.35s, pan %+.2f)\n", pan);
                    break;
                case '9':
                    audio_mixer_play_sweep(&g_mixer, 1200.0f, 150.0f, 0.35f, 0.30f, pan, AUDIO_WAVE_SAWTOOTH);
                    printf("-> Sweep Down: 1200 -> 150 Hz (0.35s, pan %+.2f)\n", pan);
                    break;
                case '-': case '_':
                    freqHz *= 0.8908987f;
                    if (freqHz < 55.0f) freqHz = 55.0f;
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case '=': case '+':
                    freqHz *= 1.1224620f;
                    if (freqHz > 3520.0f) freqHz = 3520.0f;
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case '[':
                    pan -= 0.25f;
                    if (pan < -1.0f) pan = -1.0f;
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case ']':
                    pan += 0.25f;
                    if (pan > 1.0f) pan = 1.0f;
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case 'e': case 'E':
                    envIdx = (envIdx + 1) % NUM_ENV_PRESETS;
                    audio_mixer_set_adsr(&g_mixer, ENV_PRESETS[envIdx].a, ENV_PRESETS[envIdx].d,
                                         ENV_PRESETS[envIdx].s, ENV_PRESETS[envIdx].r);
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case 'v': case 'V':
                    vibratoOn = !vibratoOn;
                    audio_mixer_set_vibrato(&g_mixer, 5.5f, vibratoOn ? 0.03f : 0.0f);
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case 't': case 'T':
                    tremoloOn = !tremoloOn;
                    audio_mixer_set_tremolo(&g_mixer, 6.0f, tremoloOn ? 0.65f : 0.0f);
                    print_status(freqHz, pan, envIdx, vibratoOn, tremoloOn);
                    break;
                case 'm': case 'M':
                    audio_set_muted(!audio_is_muted());
                    printf("  [Audio %s]\n", audio_is_muted() ? "MUTED" : "UNMUTED");
                    break;
                case ' ':
                    audio_mixer_stop_all(&g_mixer);
                    printf("  [All voices stopped]\n");
                    break;
                default:
                    break;
            }
            fflush(stdout);
        }
        terminal_sleep_ms(10);
    }

    printf("\nShutting down audio primitives...\n");
    terminal_input_destroy();
    audio_core_destroy();
    audio_mixer_destroy(&g_mixer);
    return 0;
}
