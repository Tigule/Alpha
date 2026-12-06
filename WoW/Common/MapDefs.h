#pragma once

#include "Tempest/c2ivector.h"
#include "Tempest/c3vector.h"
#include "Tempest/cimvector.h"

static const float MD_OCEAN_RAW_SCALE = -21.0f;
static const float MD_OCEAN_DEPTH_SCALE = MD_OCEAN_RAW_SCALE * (-1.0f / 36.0f);
static const float MD_MAX_DEPTH = MD_OCEAN_DEPTH_SCALE * -255.0f;
static const float WMOMM_IPP = 18.0f;
static const float WMOMM_INCHES_PER_PIXEL = WMOMM_IPP * (1.0f / 36.0f);
static const float WMOMM_QUAD_SIZE = WMOMM_INCHES_PER_PIXEL * 256.0f;
static const float SMOLTILE_SIZE = 4.1666665f;
static const float OOSMOLTILE_SIZE = 1.0f / SMOLTILE_SIZE;

struct SMOFog {
  enum EFogs {
    FOG = 0,
    UWFOG = 1,
    NUM_FOGS = 2
  };

  enum EFlags {
    F_IEBLEND = 1
  };

  struct Fog {
    float               end;
    float               startScalar;
    NTempest::CImVector color;

    void Blend(const Fog &fog, float t) {
      end += (fog.end - end) * t;
      startScalar += (fog.startScalar - startScalar) * t;

      color.Blend255RGB(NTempest::CMath::ftol_0_256_(t * 255.0f), fog.color);
    }
  };

  class Fogs {
   private:
    Fog fog[2];

   public:
    void Blend(const Fogs &fogs, float t) {
      for (UINT i = 0; i < 2; ++i) {
        fog[i].Blend(fogs.fog[i], t);
      }
    }

    Fog &operator[](UINT sub) {
#line 1627
      ASSERT(sub < NUM_FOGS);
#line 53
      return fog[sub];
    }

    const Fog &operator[](UINT index) const {
      return fog[index];
    }
  };

  UINT               flags;
  NTempest::C3Vector pos;
  float              start;
  float              end;
  Fogs               fogs;
};

struct SMOPoly {
  enum {
    F_NOCAMCOLLIDE = 2,
    F_DETAIL = 4,
    F_COLLISION = 8,
    F_HINT = 16,
    F_RENDER = 32,
    F_COLLIDE_HIT = 128
  };

  BYTE flags;
  BYTE lightmapTex;
  BYTE mtlId;
  BYTE pad[1];
};

struct SMOLightmap {
  BYTE x;
  BYTE y;
  char width;
  char height;
};

#define MD_LIQUID_NPOLY 8U

struct SWVert {
  BYTE  depth;
  BYTE  flow0Pct;
  BYTE  flow1Pct;
  BYTE  filler;
  float height;
};

struct SOVert {
  BYTE depth;
  BYTE foam;
  BYTE wet;
  BYTE filler;
};

struct SMVert {
  WORD  s;
  WORD  t;
  float height;
};

struct SLTiles {
 private:
  BYTE tiles[8][8];

 public:
  int GetLiquid(const NTempest::C2iVector &pos, UINT &liquid, int &fishable, int &deep) const {
#line 738
    ASSERT(pos.x >= 0 && pos.x < MD_LIQUID_NPOLY && pos.y >= 0 && pos.y < MD_LIQUID_NPOLY);
#line 121
    const BYTE &tile = tiles[pos.y][pos.x];
    liquid = tile & 0xF;
    fishable = (tile >> 6) & 1;
    deep = tile >> 7;
    return liquid != 0xF;
  }
  void SetLiquid(const NTempest::C2iVector &pos, UINT liquid, int fishable, int deep);
};
