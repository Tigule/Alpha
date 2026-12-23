#include <Base/Base.h>
#include "SoundInterface/SoundInterface.h"
#include <Gx/Gx.h>
#include <WowConst.h>
#include <Gx/CGxDevice.h>
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include <MapDefs.h>
#include "WorldClient/World.h"

#include "SoundInterface/ISoundInterface.h"

#include "Console/ConsoleVar.h"
#include "Console/ConsoleCommand.h"
#include "DB/DBClient/AutoCode/SoundEntriesRec.h"
#include "DB/DBClient/AutoCode/SoundWaterTypeRec.h"
#include "Event/EvtApi.h"
#include "Object/ObjectClient/Object_C.h"

#include <Os/W32/OsSound.h>
#include <Tempest/c3vector.h>

class SoundEntriesRec;
struct CVar;

struct LIQUIDINFO {
  Sound                 *m_sound;
  UINT                   m_subTypes[3];
  const SoundEntriesRec *m_soundRecords[3];
  NTempest::C3Vector     m_positionOffset[3];
  const SoundEntriesRec *m_currentRecord;
  UINT                   m_currentPlayingSound;

  void InitSoundID(UINT sType, UINT soundID) {
    FATALASSERT(sType < (sizeof(m_soundRecords) / sizeof(m_soundRecords[0])));
    m_soundRecords[sType] = g_soundEntriesDB.GetRecord(soundID);
  }
  void StartSound(UINT subType, const NTempest::C3Vector &listenerPos);
  void StopSound(int immediate);
  int  Update(const NTempest::C3Vector &listenerPos);
  void UpdateVolume();
  void Tick();

  LIQUIDINFO() : m_sound(NULL), m_currentRecord(NULL) {
    ClearSubTypes();
    ClearSoundRecords();
  }

  LIQUIDINFO(const LIQUIDINFO &rhs);
  void PreUpdate();
  void ClearSubTypes() {
    for (UINT i = 0; i < 3; ++i) {
      m_subTypes[i] = 0;
    }
  }
  void ClearSoundRecords() {
    for (UINT i = 0; i < 3; ++i) {
      m_soundRecords[i] = NULL;
    }
  }
  void RegisterSubType(UINT subType, const NTempest::C3Vector &pos) {
    FATALASSERT(subType < (sizeof(m_subTypes) / sizeof(m_subTypes[0])));
    ++m_subTypes[subType];
    m_positionOffset[subType] = pos;
    m_positionOffset[subType].z = 0.0f;
  }

 private:
  const LIQUIDINFO &operator=(const LIQUIDINFO &rhs);
};

static const float FADEINTIME = 5.0f;
static const float FADEOUTTIME = 5.0f;
static const float PANNING_DIST = 100.0f;
static const float PANNING_DIST_SQUARED = PANNING_DIST * PANNING_DIST;
static LIQUIDINFO s_liquidInfo[4];
static int        s_flags = 0;
static float      s_volume;
static int        s_paused = -1;
static int        s_elapsed = 0;
static CVar      *s_cvar;

void LIQUIDINFO::StopSound(int immediate) {
  if (m_sound) {
    m_sound->Stop(immediate ? 0.0f : FADEOUTTIME);
    m_sound = NULL;
  }
}

static void ClearAllSounds(int immediate) {
  for (UINT i = 0; i < 4; ++i) {
    s_liquidInfo[i].StopSound(immediate);
  }
}

static bool ToggleCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  if (!SStrToInt(newValue)) {
    ClearAllSounds(1);
  }
  return true;
}

static void HandleWaterAmbiences() {
  if (!(s_flags & 1) || !s_cvar->GetInt() || g_underWater) {
    return;
  }

  CGObject_C *player = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__);
  if (!player) {
    return;
  }

  int                liquidResults[9];
  NTempest::C3Vector distanceResults[9];
  CWorld::QueryLiquidSounds(player->GetWorldObject(), 9.0f, liquidResults, distanceResults);

  for (UINT liquidType = 0; liquidType < 4; ++liquidType) {
    s_liquidInfo[liquidType].ClearSubTypes();
  }
  for (UINT i = 0; i < 9; ++i) {
    if (liquidResults[i]) {
      s_liquidInfo[i & 3].RegisterSubType((i >> 2) & 3, distanceResults[i]);
    }
  }

  NTempest::C3Vector listenerPos(0.0f);
  Sound::GetListenerPosition(listenerPos);
  UINT playing = 0;
  for (UINT liquidInfoIndex = 0; liquidInfoIndex < 4; ++liquidInfoIndex) {
    if (playing >= 2) {
      s_liquidInfo[liquidInfoIndex].StopSound(0);
    } else if (s_liquidInfo[liquidInfoIndex].Update(listenerPos)) {
      ++playing;
    }
  }
  s_flags &= ~2;
}

static BOOL WaterHandler(LPCVOID dataPtr, LPVOID param) {
  HandleWaterAmbiences();
  return TRUE;
}

BOOL LIQUIDINFO::Update(const NTempest::C3Vector &listenerPos) {
  UINT subType;
  for (subType = 0; subType < 3 && !m_subTypes[subType]; ++subType) {
  }
  if (subType >= 3) {
    StopSound(0);
    return FALSE;
  }
  if (m_sound && m_currentPlayingSound != subType) {
    StopSound(0);
  }
  StartSound(subType, listenerPos);
  Tick();
  return TRUE;
}

void LIQUIDINFO::UpdateVolume() {
  if (m_sound && m_currentRecord) {
    SOUNDDEFINITION *definition = ISndInterfaceGetSndEntry(m_currentRecord->GetID());
    if (definition) {
      definition->SetFrequencyAndVolume(m_sound, 1.0f, false);
      definition->Set3DParams(m_sound, 0);
    }
  }
}

void LIQUIDINFO::Tick() {
  if (m_sound && m_currentRecord) {
    FATALASSERT(m_currentPlayingSound < (sizeof(m_positionOffset) / sizeof(m_positionOffset[0])));
    NTempest::C3Vector offset = m_positionOffset[m_currentPlayingSound];
    m_sound->SetPanning(1.0f - offset.SquaredMag() / PANNING_DIST_SQUARED);
  }
}

void LIQUIDINFO::StartSound(UINT subType, const NTempest::C3Vector &listenerPos) {
  FATALASSERT(subType < (sizeof(m_subTypes) / sizeof(m_subTypes[0])));
  if (m_sound) {
    NTempest::C3Vector pos = m_positionOffset[subType] + listenerPos;
    if (m_sound->IsPlaying()) {
      m_sound->SetPosition(pos, 0);
    }
    return;
  }
  if (s_paused > 0) {
    return;
  }

  m_currentRecord = m_soundRecords[subType];
  if (!m_currentRecord) {
    return;
  }
  SOUNDDEFINITION *desc = ISndInterfaceGetSndEntry(m_currentRecord->GetID());
  if (!desc) {
    return;
  }
  LPCSTR filename = desc->GetRandomFileName(-1);
  if (!filename || !*filename) {
    return;
  }

  NTempest::C3Vector pos = m_positionOffset[subType] + listenerPos;
  bool               startPaused = !(s_flags & 2);
  m_sound = Sound::Play3DLooped(SOUNDCATEGORY_NONE, filename, 4, 0, startPaused);
  if (m_sound) {
    desc->SetFrequencyAndVolume(m_sound, 1.0f, false);
    desc->Set3DParams(m_sound, &pos);
    if (startPaused) {
      m_sound->SetFadeIn(FADEINTIME, 1.0f);
      if (!m_sound->SetPaused(false)) {
        Sound::KillSound(m_sound);
      }
    }
    m_currentPlayingSound = subType;
  }
}

void InitializeWaterAmbiences() {
  for (UINT i = g_soundWaterTypeDB.GetNumRecords(); i--;) {
    const SoundWaterTypeRec *record = g_soundWaterTypeDB.GetRecordByIndex(i);
    if (record && record->m_soundType < 4) {
      s_liquidInfo[record->m_soundType].InitSoundID(((UINT)record->m_soundSubtype >> 2) & 3, record->m_SoundID);
    }
  }
  s_flags |= 1;
  s_cvar = CVar::Register("MapWaterSounds", "", 0, "1", ToggleCallback, DEFAULT, false, 0);
  EventRegister(EVENT_ID_IDLE, WaterHandler);
  s_elapsed = 0;
}

void ShutdownWaterAmbiences() {
  s_paused = -1;
  ClearAllSounds(1);
  s_flags = 0;
  EventUnregister(EVENT_ID_IDLE, WaterHandler);
}

void WaterAmbiencesUnderwaterChanged() {
  if (g_underWater) {
    ClearAllSounds(1);
  } else {
    s_flags |= 2;
  }
}

void SndInterfaceWaterSetPaused(bool p) {
  int paused = p ? 1 : 0;
  if (p && paused != s_paused) {
    for (UINT i = 0; i < 4; ++i) {
      if (s_liquidInfo[i].m_sound) {
        Sound::KillSound(s_liquidInfo[i].m_sound);
      }
      s_liquidInfo[i].m_sound = NULL;
    }
  }
  s_paused = paused;
}

void SndInterfaceWaterUpdateVolume(float volume) {
  s_volume = volume;
  for (UINT i = 0; i < 4; ++i) {
    s_liquidInfo[i].UpdateVolume();
  }
}
