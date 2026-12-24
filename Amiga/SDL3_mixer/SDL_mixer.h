#ifndef CTH_MIXER_SHIM_H
#define CTH_MIXER_SHIM_H
#include <SDL3/SDL.h>
struct MIX_Mixer { int dummy; }; struct MIX_Track { int dummy; }; struct MIX_Audio { int dummy; };
typedef void (*MIX_TrackStoppedCallback)(void *, MIX_Track *);
#define MIX_PROP_AUDIO_LOAD_IOSTREAM_POINTER "a"
#define MIX_PROP_AUDIO_LOAD_CLOSEIO_BOOLEAN "a"
#define MIX_PROP_AUDIO_LOAD_PREFERRED_MIXER_POINTER "a"
#define MIX_PROP_AUDIO_LOAD_PREDECODE_BOOLEAN "a"
#define MIX_PROP_PLAY_LOOPS_NUMBER "a"
SHIM bool MIX_Init(void) { return true; }
SHIM void MIX_Quit(void) {}
SHIM MIX_Mixer *MIX_CreateMixerDevice(SDL_AudioDeviceID, const SDL_AudioSpec *) { static MIX_Mixer m; return &m; }
SHIM void MIX_DestroyMixer(MIX_Mixer *) {}
SHIM MIX_Track *MIX_CreateTrack(MIX_Mixer *) { return new MIX_Track; }
SHIM void MIX_DestroyTrack(MIX_Track *t) { delete t; }
SHIM bool MIX_SetTrackStoppedCallback(MIX_Track *, MIX_TrackStoppedCallback, void *) { return true; }
SHIM bool MIX_SetTrackGain(MIX_Track *, float) { return true; }
SHIM bool MIX_SetTrackFrequencyRatio(MIX_Track *, float) { return true; }
SHIM bool MIX_SetTrackAudio(MIX_Track *, MIX_Audio *) { return true; }
SHIM bool MIX_PlayTrack(MIX_Track *, SDL_PropertiesID) { return true; }
SHIM bool MIX_PauseTrack(MIX_Track *) { return true; }
SHIM bool MIX_ResumeTrack(MIX_Track *) { return true; }
SHIM bool MIX_StopTrack(MIX_Track *, Sint64) { return true; }
SHIM bool MIX_TrackPaused(MIX_Track *) { return false; }
SHIM MIX_Audio *MIX_LoadAudio_IO(MIX_Mixer *, SDL_IOStream *s, bool, bool c) { if (c) SDL_CloseIO(s); return new MIX_Audio; }
SHIM MIX_Audio *MIX_LoadAudioWithProperties(SDL_PropertiesID) { return new MIX_Audio; }
SHIM void MIX_DestroyAudio(MIX_Audio *a) { delete a; }
#endif
