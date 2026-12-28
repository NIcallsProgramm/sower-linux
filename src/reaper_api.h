#pragma once
// Reduced and adapted from Cockos REAPER SDK 7.86 for Linux x86-64.
/***************************************
*** REAPER Plug-in API
**
** Copyright (C) 2006-2015, Cockos Incorporated
**
**    This software is provided 'as-is', without any express or implied
**    warranty.  In no event will the authors be held liable for any damages
**    arising from the use of this software.
**
**    Permission is granted to anyone to use this software for any purpose,
**    including commercial applications, and to alter it and redistribute it
**    freely, subject to the following restrictions:
**
**    1. The origin of this software must not be misrepresented; you must not
**       claim that you wrote the original software. If you use this software
**       in a product, an acknowledgment in the product documentation would be
**       appreciated but is not required.
**    2. Altered source versions must be plainly marked as such, and must not be
**       misrepresented as being the original software.
**    3. This notice may not be removed or altered from any source distribution.
**
** Notes: the C++ interfaces used require MSVC on win32, or at least the MSVC-compatible C++ ABI. Sorry,
* mingw users :(
**
*/

// Adapted API signatures from reaper_plugin_functions.h
/*
*  Copyright 2006 and later, Cockos Incorporated
*
*  This software is provided 'as-is', without any express or implied
*  warranty.  In no event will the authors be held liable for any damages
*  arising from the use of this software.
*
*  Permission is granted to anyone to use this software for any purpose,
*  including commercial applications, and to alter it and redistribute it
*  freely, subject to the following restrictions:
*
*  1. The origin of this software must not be misrepresented; you must not
*     claim that you wrote the original software. If you use this software
*     in a product, an acknowledgment in the product documentation would be
*     appreciated but is not required.
*  2. Altered source versions must be plainly marked as such, and must not be
*     misrepresented as being the original software.
*  3. This notice may not be removed or altered from any source distribution.
*/

#include <pthread.h>
#include <cstdio>
using HWND = void *;
using ReaSample = double;
struct MediaTrack;
struct MediaItem;
struct MediaItem_Take;
struct ReaProject;
struct GUID;
struct PCM_source_peaktransfer_t;
struct ProjectStateContext;
struct Host {
  int caller_version;
  HWND hwnd_main;
  int (*Register)(const char *, void *);
  void *(*GetFunc)(const char *);
};
struct Action {
  struct {
    unsigned char fVirt;
    unsigned short key, cmd;
  } accel;
  const char *desc;
};
struct MIDI_event_t {
  int frame_offset;
  int size; // bytes used by midi_message, can be >3, but should never be <3, even if a short 1 or 2 byte
            // msg
  unsigned char midi_message[4]; // size is number of bytes valid -- can be more than 4!

  // new helpers
  bool is_note() const { return (midi_message[0] & 0xe0) == 0x80; }
  bool is_note_on() const { return (midi_message[0] & 0xf0) == 0x90 && midi_message[2]; }
  bool is_note_off() const {
    switch (midi_message[0] & 0xf0) {
    case 0x80:
      return true;
    case 0x90:
      return midi_message[2] == 0;
    }
    return false;
  }

  enum { CC_ALL_SOUND_OFF = 120, CC_ALL_NOTES_OFF = 123, CC_EOF_INDICATOR = CC_ALL_NOTES_OFF };
};

class MIDI_eventlist {
public:
  virtual void AddItem(MIDI_event_t *evt) = 0;
  virtual MIDI_event_t *EnumItems(int *bpos) = 0;
  virtual void DeleteItem(int bpos) = 0;
  virtual int GetSize() = 0; // size of block in bytes
  virtual void Empty() = 0;

protected:
  // this is only defined in REAPER 4.60+, for 4.591 and earlier you should delete only via the
  // implementation pointer
  virtual ~MIDI_eventlist() {}
};

typedef struct _PCM_source_transfer_t {
  double time_s; // start time of block

  double samplerate; // desired output samplerate and channels
  int nch;

  int length; // desired length in sample(pair)s of output

  ReaSample *samples; // samples filled in (the caller allocates this)
  int samples_out;    // updated with number of sample(pair)s actually rendered

  MIDI_eventlist *midi_events;

  double approximate_playback_latency; // 0.0 if not supported
  double absolute_time_s;
  double force_bpm;
} PCM_source_transfer_t;

class PCM_source {
public:
  virtual ~PCM_source() {}

  virtual PCM_source *Duplicate() = 0;

  virtual bool IsAvailable() = 0;
  virtual void SetAvailable(bool) {} // optional, if called with avail=false, close files/etc, and so on
  virtual const char *GetType() = 0;
  virtual const char *GetFileName() { return NULL; } // return NULL if no filename (not purely a file)
  virtual bool
  SetFileName(const char *newfn) = 0; // return TRUE if supported, this will only be called when offline

  virtual PCM_source *GetSource() { return NULL; }
  virtual void SetSource(PCM_source *) {}
  virtual int GetNumChannels() = 0;   // return number of channels
  virtual double GetSampleRate() = 0; // returns preferred sample rate. if < 1.0 then it is assumed to be
                                      // silent (or MIDI)
  virtual double GetLength() = 0;     // length in seconds
  virtual double GetLengthBeats() { return -1.0; } // length in beats if supported
  virtual int GetBitsPerSample() {
    return 0;
  } // returns bits/sample, if available. only used for metadata purposes, since everything returns as
    // doubles anyway
  virtual double GetPreferredPosition() { return -1.0; } // not supported returns -1

  virtual int PropertiesWindow(HWND hwndParent) = 0;

  virtual void GetSamples(PCM_source_transfer_t *block) = 0;
  virtual void GetPeakInfo(PCM_source_peaktransfer_t *block) = 0;

  virtual void SaveState(ProjectStateContext *ctx) = 0;
  virtual int LoadState(const char *firstline, ProjectStateContext *ctx) = 0; // -1 on error

  // these are called by the peaks building UI to build peaks for files.
  virtual void Peaks_Clear(bool deleteFile) = 0;
  virtual int PeaksBuild_Begin() = 0;   // returns nonzero if building is opened, otherwise it may mean
                                        // building isn't necessary
  virtual int PeaksBuild_Run() = 0;     // returns nonzero if building should continue
  virtual void PeaksBuild_Finish() = 0; // called when done

  virtual int Extended(int, void *, void *, void *) { return 0; } // return 0 if unsupported
};

typedef struct _REAPER_preview_register_t {
  /*
  ** Note: you must initialize/deinitialize the cs/mutex (depending on OS) manually, and use it if
  * accessing most parameters while the preview is active.
  */

#ifdef _WIN32
  CRITICAL_SECTION cs;
#else
  pthread_mutex_t mutex;
#endif
  PCM_source *src;
  int m_out_chan; // &1024 means mono, low 10 bits are index of first channel
  double curpos;
  bool loop;
  double volume;

  double peakvol[2];
  void *preview_track; // used for track previews, but only if m_out_chan == -1
} preview_register_t;

namespace api {
inline void (*DockWindowAddEx)(HWND hwnd, const char *name, const char *identstr, bool allowShow);
inline void (*DockWindowActivate)(HWND hwnd);
inline void (*DockWindowRemove)(HWND hwnd);
inline int (*DockIsChildOfDock)(HWND hwnd, bool *isFloatingDockerOut);
inline int (*ShowMessageBox)(const char *, const char *, int);
inline bool (*AddExtensionsMainMenu)();
inline ReaProject *(*EnumProjects)(int idx, char *projfnOutOptional, int projfnOutOptional_sz);
inline int (*GetProjectStateChangeCount)(ReaProject *proj);
inline double (*GetPlayPositionEx)(ReaProject *proj);
inline int (*GetPlayStateEx)(ReaProject *proj);
inline double (*GetCursorPositionEx)(ReaProject *proj);
inline void (*OnPlayButtonEx)(ReaProject *proj);
inline void (*OnStopButtonEx)(ReaProject *proj);
inline void (*GetSet_LoopTimeRange2)(ReaProject *proj, bool isSet, bool isLoop, double *startOut,
                                     double *endOut, bool allowautoseek);
inline int (*GetSetRepeatEx)(ReaProject *proj, int val);
inline void (*SetEditCurPos2)(ReaProject *proj, double time, bool moveview, bool seekplay);
inline double (*TimeMap_GetMeasureInfo)(ReaProject *proj, int measure, double *qn_startOut,
                                        double *qn_endOut, int *timesig_numOut, int *timesig_denomOut,
                                        double *tempoOut);
inline int (*TimeMap_QNToMeasures)(ReaProject *proj, double qn, double *qnMeasureStartOutOptional,
                                   double *qnMeasureEndOutOptional);
inline double (*TimeMap2_QNToTime)(ReaProject *proj, double qn);
inline double (*TimeMap2_timeToQN)(ReaProject *proj, double tpos);
inline bool (*GetTrackName)(MediaTrack *track, char *bufOut, int bufOut_sz);
inline int (*CountTracks)(ReaProject *projOptional);
inline MediaTrack *(*GetTrack)(ReaProject *proj, int trackidx);
inline MediaTrack *(*GetSelectedTrack)(ReaProject *proj, int seltrackidx);
inline int (*CountSelectedTracks)(ReaProject *proj);
inline GUID *(*GetTrackGUID)(MediaTrack *tr);
inline void (*guidToString)(const GUID *g, char *destNeed64);
inline const char *(*GetTrackMIDINoteNameEx)(ReaProject *proj, MediaTrack *track, int pitch, int chan);
inline double (*GetMediaTrackInfo_Value)(MediaTrack *tr, const char *parmname);
inline MediaItem *(*GetTrackMediaItem)(MediaTrack *tr, int itemidx);
inline int (*CountTrackMediaItems)(MediaTrack *track);
inline double (*GetMediaItemInfo_Value)(MediaItem *item, const char *parmname);
inline bool (*SetMediaItemInfo_Value)(MediaItem *item, const char *parmname, double newvalue);
inline MediaItem_Take *(*GetActiveTake)(MediaItem *item);
inline bool (*TakeIsMIDI)(MediaItem_Take *take);
inline MediaItem *(*CreateNewMIDIItemInProj)(MediaTrack *track, double starttime, double endtime,
                                             const bool *qnInOptional);
inline bool (*DeleteTrackMediaItem)(MediaTrack *tr, MediaItem *it);
inline int (*CountTakes)(MediaItem *item);
inline double (*GetMediaItemTakeInfo_Value)(MediaItem_Take *take, const char *parmname);
inline PCM_source *(*GetMediaItemTake_Source)(MediaItem_Take *take);
inline double (*GetMediaSourceLength)(PCM_source *source, bool *lengthIsQNOut);
inline MediaTrack *(*GetMediaItem_Track)(MediaItem *item);
inline bool (*MIDI_GetTrackHash)(MediaTrack *track, bool notesonly, char *hashOut, int hashOut_sz);
inline bool (*MIDI_GetNote)(MediaItem_Take *take, int noteidx, bool *selectedOut, bool *mutedOut,
                            double *startppqposOut, double *endppqposOut, int *chanOut, int *pitchOut,
                            int *velOut);
inline double (*MIDI_GetPPQPosFromProjQN)(MediaItem_Take *take, double projqn);
inline double (*MIDI_GetProjQNFromPPQPos)(MediaItem_Take *take, double ppqpos);
inline bool (*MIDI_InsertNote)(MediaItem_Take *take, bool selected, bool muted, double startppqpos,
                               double endppqpos, int chan, int pitch, int vel,
                               const bool *noSortInOptional);
inline bool (*MIDI_DeleteNote)(MediaItem_Take *take, int noteidx);
inline bool (*MIDI_SetNote)(MediaItem_Take *take, int noteidx, const bool *selectedInOptional,
                            const bool *mutedInOptional, const double *startppqposInOptional,
                            const double *endppqposInOptional, const int *chanInOptional,
                            const int *pitchInOptional, const int *velInOptional,
                            const bool *noSortInOptional);
inline void (*MIDI_Sort)(MediaItem_Take *take);
inline int (*MIDI_CountEvts)(MediaItem_Take *take, int *notecntOut, int *ccevtcntOut,
                             int *textsyxevtcntOut);
inline bool (*MIDI_SetItemExtents)(MediaItem *item, double startQN, double endQN);
inline int (*GetProjExtState)(ReaProject *proj, const char *extname, const char *key, char *valOutNeedBig,
                              int valOutNeedBig_sz);
inline int (*SetProjExtState)(ReaProject *proj, const char *extname, const char *key, const char *value);
inline const char *(*GetExtState)(const char *section, const char *key);
inline void (*SetExtState)(const char *section, const char *key, const char *value, bool persist);
inline void (*UpdateArrange)();
inline void (*Undo_BeginBlock2)(ReaProject *proj);
inline void (*Undo_EndBlock2)(ReaProject *proj, const char *descchange, int extraflags);
inline int (*Undo_DoUndo2)(ReaProject *proj);
inline int (*Undo_DoRedo2)(ReaProject *proj);
inline void (*MarkProjectDirty)(ReaProject *proj);
inline bool (*ValidatePtr2)(ReaProject *proj, void *pointer, const char *ctypename);
inline int (*PlayTrackPreview2)(ReaProject *proj, preview_register_t *preview);
inline int (*StopTrackPreview2)(ReaProject *proj, preview_register_t *preview);
inline void (*RefreshToolbar2)(int section_id, int command_id);
inline bool load(Host *host) {
#define LOAD(name)                                                                                       \
  if (!(name = reinterpret_cast<decltype(name)>(host->GetFunc(#name)))) {                                \
    std::fprintf(stderr, "Sower: missing %s\n", #name);                                                  \
    return false;                                                                                        \
  }
  LOAD(DockWindowAddEx)
  LOAD(DockWindowActivate)
  LOAD(DockWindowRemove)
  LOAD(DockIsChildOfDock)
  LOAD(ShowMessageBox)
  LOAD(AddExtensionsMainMenu)
  LOAD(EnumProjects)
  LOAD(GetProjectStateChangeCount)
  LOAD(GetPlayPositionEx)
  LOAD(GetPlayStateEx)
  LOAD(GetCursorPositionEx)
  LOAD(OnPlayButtonEx)
  LOAD(OnStopButtonEx)
  LOAD(GetSet_LoopTimeRange2)
  LOAD(GetSetRepeatEx)
  LOAD(SetEditCurPos2)
  LOAD(TimeMap_GetMeasureInfo)
  LOAD(TimeMap_QNToMeasures)
  LOAD(TimeMap2_QNToTime)
  LOAD(TimeMap2_timeToQN)
  LOAD(GetTrackName)
  LOAD(CountTracks)
  LOAD(GetTrack)
  LOAD(GetSelectedTrack)
  LOAD(CountSelectedTracks)
  LOAD(GetTrackGUID)
  LOAD(guidToString)
  LOAD(GetTrackMIDINoteNameEx)
  LOAD(GetMediaTrackInfo_Value)
  LOAD(GetTrackMediaItem)
  LOAD(CountTrackMediaItems)
  LOAD(GetMediaItemInfo_Value)
  LOAD(SetMediaItemInfo_Value)
  LOAD(GetActiveTake)
  LOAD(TakeIsMIDI)
  LOAD(CreateNewMIDIItemInProj)
  LOAD(DeleteTrackMediaItem)
  LOAD(CountTakes)
  LOAD(GetMediaItemTakeInfo_Value)
  LOAD(GetMediaItemTake_Source)
  LOAD(GetMediaSourceLength)
  LOAD(GetMediaItem_Track)
  LOAD(MIDI_GetTrackHash)
  LOAD(MIDI_GetNote)
  LOAD(MIDI_GetPPQPosFromProjQN)
  LOAD(MIDI_GetProjQNFromPPQPos)
  LOAD(MIDI_InsertNote)
  LOAD(MIDI_DeleteNote)
  LOAD(MIDI_SetNote)
  LOAD(MIDI_Sort)
  LOAD(MIDI_CountEvts)
  LOAD(MIDI_SetItemExtents)
  LOAD(GetProjExtState)
  LOAD(SetProjExtState)
  LOAD(GetExtState)
  LOAD(SetExtState)
  LOAD(UpdateArrange)
  LOAD(Undo_BeginBlock2)
  LOAD(Undo_EndBlock2)
  LOAD(Undo_DoUndo2)
  LOAD(Undo_DoRedo2)
  LOAD(MarkProjectDirty)
  LOAD(ValidatePtr2)
  LOAD(PlayTrackPreview2)
  LOAD(StopTrackPreview2)
  LOAD(RefreshToolbar2)
#undef LOAD
  return true;
}
} // namespace api
