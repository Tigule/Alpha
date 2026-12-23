#include <Base/Base.h>
#include "SoundInterface.h"
#include <Gx/Gx.h>
#include <WowConst.h>

#include "Console/ConsoleCommand.h"
#include "Object/Object.h"
#include "SoundInterface/ISoundInterface.h"
#include <Os/OsTime.h>


static int    s_lastPlayTime = -1;
static Sound *s_sound = NULL;
static int    s_priority = -1;

void SndInterfaceZoneIntroIdler() {
  if (s_sound && !s_sound->IsPlaying()) {
    Sound::KillSound(s_sound);
  }
}

static BOOL CCommand_ZoneIntroReset(LPCSTR command, LPCSTR arguments) {
  s_lastPlayTime = -1;
  return TRUE;
}

void SndInterfaceZoneIntroInitialize() {
  ConsoleCommandRegister("zoneintroreset", CCommand_ZoneIntroReset, DEBUG, 0);
}

void SndInterfaceZoneIntroDestroy() {
  Sound::KillSound(s_sound);
  s_lastPlayTime = -1;
  ConsoleCommandUnregister("zoneintroreset");
}

void SndInterfaceRegisterNewZoneIntro(int soundID, int priority) {
  if (soundID && !SndInterfaceIsZoneMusicPaused()) {
    if (!s_sound || !s_sound->IsPlaying() || priority > s_priority) {
      Sound::KillSound(s_sound);

      int currentTime = OsGetAsyncTimeMs();
      if (s_lastPlayTime == -1 || s_lastPlayTime + 3600000 <= currentTime) {
        SOUNDDEFINITION *definition = ISndInterfaceGetSndEntry(soundID);
        if (definition) {
          LPCSTR filename = definition->GetRandomFileName(-1);
          if (filename && *filename) {
            s_sound = Sound::Play2D(SOUNDCATEGORY_NONE, filename, 6, true);
            if (s_sound) {
              s_priority = priority;
              s_lastPlayTime = OsGetAsyncTimeMs();
              definition->SetFrequencyAndVolume(s_sound, 1.0f, false);
              if (!s_sound->SetPaused(false)) {
                Sound::KillSound(s_sound);
              }
            }
          }
        }
      }
    }
  } else if (s_sound) {
    s_sound->Stop(3.0f);
  }
}

void SndInterfaceZoneIntroStop() {
  Sound::KillSound(s_sound);
}
