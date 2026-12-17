#include "sound_font.h"
#include "../logger.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TSF_IMPLEMENTATION
#include "tinysoundfont/tsf.h"

SoundFontVoices sound_font_create(const SoundFontDesc* desc) {
    SoundFontVoices sf;
    memset(&sf, 0, sizeof(sf));
    sf.presetIndex = -1;

    if (!desc || !desc->filepath) return sf;

    uint32_t sampleRate = (desc->sampleRate > 0) ? desc->sampleRate : 44100;
    tsf* h = tsf_load_filename(desc->filepath);
    if (!h) {
        LOG_ERROR("sound_font_create: failed to load '%s'", desc->filepath);
        return sf;
    }

    tsf_set_output(h, TSF_STEREO_INTERLEAVED, (int)sampleRate, 0);

    int idx = tsf_get_presetindex(h, desc->bank, desc->preset);
    if (idx < 0 && tsf_get_presetcount(h) > 0) idx = 0;
    sf.handle      = (void*)h;
    sf.presetIndex = idx;
    return sf;
}

void sound_font_destroy(SoundFontVoices* voices) {
    if (!voices) return;
    audio_spinlock_lock(&voices->lock);
    if (voices->handle) {
        tsf_close((tsf*)voices->handle);
        voices->handle = NULL;
    }
    voices->presetIndex = -1;
    audio_spinlock_unlock(&voices->lock);
}

int sound_font_get_preset_count(const SoundFontVoices* voices) {
    if (!voices || !voices->handle) return 0;
    return tsf_get_presetcount((const tsf*)voices->handle);
}

const char* sound_font_get_preset_name(const SoundFontVoices* voices, int presetIndex) {
    if (!voices || !voices->handle) return "(none)";
    const char* name = tsf_get_presetname((const tsf*)voices->handle, presetIndex);
    return name ? name : "(unnamed)";
}

void sound_font_set_preset(SoundFontVoices* voices, int presetIndex) {
    if (!voices || !voices->handle) return;
    int count = tsf_get_presetcount((const tsf*)voices->handle);
    if (presetIndex < 0 || presetIndex >= count) return;
    audio_spinlock_lock(&voices->lock);
    voices->presetIndex = presetIndex;
    audio_spinlock_unlock(&voices->lock);
}

void sound_font_set_bank_preset(SoundFontVoices* voices, int bank, int presetNumber) {
    if (!voices || !voices->handle) return;
    int idx = tsf_get_presetindex((const tsf*)voices->handle, bank, presetNumber);
    if (idx >= 0) {
        audio_spinlock_lock(&voices->lock);
        voices->presetIndex = idx;
        audio_spinlock_unlock(&voices->lock);
    }
}

void sound_font_note_on(SoundFontVoices* voices, int midiNote, float velocity) {
    if (!voices || !voices->handle || voices->presetIndex < 0) return;
    if (midiNote < 0 || midiNote > 127) return;
    if (velocity < 0.0f) velocity = 0.0f;
    if (velocity > 1.0f) velocity = 1.0f;
    audio_spinlock_lock(&voices->lock);
    tsf_note_on((tsf*)voices->handle, voices->presetIndex, midiNote, velocity);
    audio_spinlock_unlock(&voices->lock);
}

void sound_font_note_off(SoundFontVoices* voices, int midiNote) {
    if (!voices || !voices->handle || voices->presetIndex < 0) return;
    if (midiNote < 0 || midiNote > 127) return;
    audio_spinlock_lock(&voices->lock);
    tsf_note_off((tsf*)voices->handle, voices->presetIndex, midiNote);
    audio_spinlock_unlock(&voices->lock);
}

void sound_font_all_notes_off(SoundFontVoices* voices) {
    if (!voices || !voices->handle) return;
    audio_spinlock_lock(&voices->lock);
    tsf_note_off_all((tsf*)voices->handle);
    audio_spinlock_unlock(&voices->lock);
}

void sound_font_render_stereo(SoundFontVoices* voices, float* outStereo, int numFrames, bool mix) {
    if (!voices || !voices->handle || !outStereo || numFrames <= 0) return;
    audio_spinlock_lock(&voices->lock);
    tsf_render_float((tsf*)voices->handle, outStereo, numFrames, mix ? 1 : 0);
    audio_spinlock_unlock(&voices->lock);
}
