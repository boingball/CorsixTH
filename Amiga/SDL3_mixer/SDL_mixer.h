#ifndef CTH_MIXER_SHIM_H
#define CTH_MIXER_SHIM_H
/* The part of SDL3_mixer the game uses; see sound.cpp. There is no music. */
#include <SDL3/SDL.h>
struct MIX_Mixer; struct MIX_Track; struct MIX_Audio;
typedef void (*MIX_TrackStoppedCallback)(void *, MIX_Track *);
#define MIX_PROP_AUDIO_LOAD_IOSTREAM_POINTER "a"
#define MIX_PROP_AUDIO_LOAD_CLOSEIO_BOOLEAN "a"
#define MIX_PROP_AUDIO_LOAD_PREFERRED_MIXER_POINTER "a"
#define MIX_PROP_AUDIO_LOAD_PREDECODE_BOOLEAN "a"
#define MIX_PROP_PLAY_LOOPS_NUMBER "loops"
SHIM bool MIX_Init(void) { return true; }
SHIM void MIX_Quit(void) {}
MIX_Mixer *MIX_CreateMixerDevice(SDL_AudioDeviceID, const SDL_AudioSpec *);
void MIX_DestroyMixer(MIX_Mixer *);
MIX_Track *MIX_CreateTrack(MIX_Mixer *);
bool MIX_SetTrackStoppedCallback(MIX_Track *, MIX_TrackStoppedCallback, void *);
bool MIX_SetTrackGain(MIX_Track *, float);
bool MIX_SetTrackFrequencyRatio(MIX_Track *, float);
bool MIX_SetTrackAudio(MIX_Track *, MIX_Audio *);
bool MIX_PlayTrack(MIX_Track *, SDL_PropertiesID loops);
bool MIX_PauseTrack(MIX_Track *);
bool MIX_ResumeTrack(MIX_Track *);
bool MIX_StopTrack(MIX_Track *, Sint64);
bool MIX_TrackPaused(MIX_Track *);
MIX_Audio *MIX_LoadAudio_IO(MIX_Mixer *, SDL_IOStream *, bool, bool);
SHIM MIX_Audio *MIX_LoadAudioWithProperties(SDL_PropertiesID) { return NULL; }
void MIX_DestroyAudio(MIX_Audio *);
unsigned long shim_audio_bytes(MIX_Audio *); bool shim_audio_busy(MIX_Audio *);
void shim_sound_pump(unsigned ms); /* calls what waits for the end of a sound; ms: time that passed, for the PC build */
#endif
