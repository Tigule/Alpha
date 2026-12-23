#pragma once

namespace NTempest {
  class C3Vector;
}

typedef DWORD_PTR HWORLDOBJECT;

void AreaListInitialize();
void AreaListShutdown();

BOOL AreaListGetName(UINT continentID, UINT areaID, UINT subAreaID, char *buffer, UINT size, int fullName);

void AreaListRegisterLocation(const NTempest::C3Vector &location, UINT continent, HWORLDOBJECT worldObject);

int AreaListZoneHasBreathParticles(HWORLDOBJECT worldObject, UINT continentID, const NTempest::C3Vector &position);
