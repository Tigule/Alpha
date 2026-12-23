#pragma once

#include <Model/Model.h>

#include "Object/ObjectClient/AnimCompiles.h"
#include "Object_C.h"
#include "Object/MovementData.h"
#include "Object/Unit.h"
#include "Object/UnitCombat.h"
#include "WowServices/WDataStore.h"

#include <Tempest/c3ivector.h>

class CreatureDisplayInfoRec;
class CreatureModelDataRec;
class NPCSoundsRec;
struct Sound;
class UnitBloodRec;
class CGItem_C;
class CGGameObject_C;
class CGGameObject_C_Type_Chair;
class CGCamera;
class CGInputControl;
struct ItemEnchantment;
struct HPLAYERNAME__;
typedef HPLAYERNAME__ *HPLAYERNAME;
struct HCHARGEOSET__;
typedef HCHARGEOSET__ *HCHARGEOSET;
template <class T>
class TSStackArray;
class CDataStore;
class CGUnit_C;

extern UINT g_specialSpellIDs[43];

void LoadUnitDefs();

enum MISS_REASON {
  MISS_NONE = 0,
  MISS_PHYSICAL = 1,
  MISS_RESIST = 2,
  MISS_IMMUNE = 3,
  MISS_EVADED = 4,
  MISS_DODGED = 5,
  MISS_PARRIED = 6,
  MISS_BLOCKED = 7,
  MISS_TEMPIMMUNE = 8,
  MISS_DEFLECTED = 9,
  MISS_NUMMISSTYPES = 10
};

enum SPELL_VISUAL_ATTACHMENT {
  SPELL_VISUAL_ATTACH_HEAD = 0,
  SPELL_VISUAL_ATTACH_CHEST = 1,
  SPELL_VISUAL_ATTACH_BASE = 2,
  SPELL_VISUAL_ATTACH_LEFT_HAND = 3,
  SPELL_VISUAL_ATTACH_RIGHT_HAND = 4,
  SPELL_VISUAL_ATTACH_BREATH = 5,
  SPELL_VISUAL_ATTACH_SPECIAL1 = 6,
  SPELL_VISUAL_ATTACH_SPECIAL2 = 7,
  SPELL_VISUAL_ATTACH_SPECIAL3 = 8,
  NUM_SPELL_VISUAL_ATTACH = 9
};

struct MISSILESTRUCT {
  CGUnit_C          *caster;
  UINT               spellID;
  WOWGUID            target;
  NTempest::C3Vector startPosition;
  NTempest::C3Vector destination;
  float              speed;
  UINT               ammoDisplayID;
  int                inventoryType;
  UINT               missileEffect;
  UINT               missileVictimEffect;
  UINT               missilePathType;
  bool               hits;
  MISS_REASON        reason;
  int                sound;
};

void UnitEffectAddMissile(const MISSILESTRUCT &desc, int durationOffset);

void UnitUpdateMovementAnim(const WOWGUID &unit);
BOOL UnitHealthUpdateHandler(WOWGUID unit, UINT offset, UINT bytes, LPCVOID oldValue, LPVOID param);
void OnMoveUpdate(WOWGUID unit, DWORD eventTime);
BOOL MoveHeartBeatHandler(LPCVOID packetData, LPVOID param);
BOOL OnUnitCombatEvent(LPVOID param, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
BOOL Player_C_AppFocusMovementHandler(int focus);
BOOL OnUpdateInventoryComponent(WOWGUID guid, UINT offset, UINT bytes, LPCVOID prevValue, LPVOID param);

enum UNITEFFECTSPECIALS {
  SPECIALEFFECT_LOOTART = 0,
  SPECIALEFFECT_LEVELUP = 1,
  SPECIALEFFECT_FOOTSTEPSPRAYSNOW = 2,
  SPECIALEFFECT_FOOTSTEPSPRAYSNOWWALK = 3,
  SPECIALEFFECT_FOOTSTEPDIRT = 4,
  SPECIALEFFECT_FOOTSTEPDIRTWALK = 5,
  SPECIALEFFECT_COLDBREATH = 6,
  SPECIALEFFECT_UNDERWATERBUBBLES = 7,
  SPECIALEFFECT_COMBATBLOODSPURTFRONT = 8,
  SPECIALEFFECT_UNUSED = 9,
  SPECIALEFFECT_COMBATBLOODSPURTBACK = 10,
  SPECIALEFFECT_HITSPLATPHYSICALSMALL = 11,
  SPECIALEFFECT_HITSPLATPHYSICALBIG = 12,
  SPECIALEFFECT_HITSPLATHOLYSMALL = 13,
  SPECIALEFFECT_HITSPLATHOLYBIG = 14,
  SPECIALEFFECT_HITSPLATFIRESMALL = 15,
  SPECIALEFFECT_HITSPLATFIREBIG = 16,
  SPECIALEFFECT_HITSPLATNATURESMALL = 17,
  SPECIALEFFECT_HITSPLATNATUREBIG = 18,
  SPECIALEFFECT_HITSPLATFROSTSMALL = 19,
  SPECIALEFFECT_HITSPLATFROSTBIG = 20,
  SPECIALEFFECT_HITSPLATSHADOWSMALL = 21,
  SPECIALEFFECT_HITSPLATSHADOWBIG = 22,
  SPECIALEFFECT_COMBATBLOODSPURTFRONTLARGE = 23,
  SPECIALEFFECT_COMBATBLOODSPURTBACKLARGE = 24,
  SPECIALEFFECT_FIZZLEPHYSICAL = 25,
  SPECIALEFFECT_FIZZLEHOLY = 26,
  SPECIALEFFECT_FIZZLEFIRE = 27,
  SPECIALEFFECT_FIZZLENATURE = 28,
  SPECIALEFFECT_FIZZLEFROST = 29,
  SPECIALEFFECT_FIZZLESHADOW = 30,
  SPECIALEFFECT_COMBATBLOODSPURTGREENFRONT = 31,
  SPECIALEFFECT_COMBATBLOODSPURTGREENFRONTLARGE = 32,
  SPECIALEFFECT_COMBATBLOODSPURTGREENBACK = 33,
  SPECIALEFFECT_COMBATBLOODSPURTGREENBACKLARGE = 34,
  SPECIALEFFECT_FOOTSTEPSPRAYWATER = 35,
  SPECIALEFFECT_FOOTSTEPSPRAYWATERWALK = 36,
  SPECIALEFFECT_CHARACTERSHAPESHIFT = 37,
  SPECIALEFFECT_COMBATBLOODSPURTBLACKFRONT = 38,
  SPECIALEFFECT_COMBATBLOODSPURTBLACKFRONTLARGE = 39,
  SPECIALEFFECT_COMBATBLOODSPURTBLACKBACK = 40,
  SPECIALEFFECT_COMBATBLOODSPURTBLACKBACKLARGE = 41,
  SPECIALEFFECT_RES_EFFECT = 42,
  NUM_UNITEFFECTSPECIALS = 43,
  SPECIALEFFECT_NONE = -1
};

enum ANIM_STATE {
  ANIM_STATE_NONE = 0,
  ANIM_STATE_DEAD = 1,
  ANIM_STATE_SPELL = 2,
  ANIM_STATE_IDLE = 3,
  ANIM_STATE_STOP = 4,
  ANIM_STATE_WALK = 5,
  ANIM_STATE_RUN = 6,
  ANIM_STATE_WALK_BACKWARDS = 7,
  ANIM_STATE_STRAFE_WALK_LEFT = 8,
  ANIM_STATE_STRAFE_WALK_RIGHT = 9,
  ANIM_STATE_STRAFE_RUN_LEFT = 10,
  ANIM_STATE_STRAFE_RUN_RIGHT = 11,
  ANIM_STATE_DIAG_WALK_LEFT = 12,
  ANIM_STATE_DIAG_WALK_RIGHT = 13,
  ANIM_STATE_DIAG_RUN_LEFT = 14,
  ANIM_STATE_DIAG_RUN_RIGHT = 15,
  ANIM_STATE_DIAG_BACKWARDS_LEFT = 16,
  ANIM_STATE_DIAG_BACKWARDS_RIGHT = 17,
  ANIM_STATE_TURNING_LEFT = 18,
  ANIM_STATE_TURNING_RIGHT = 19,
  ANIM_STATE_SWIM_IDLE = 20,
  ANIM_STATE_SWIM = 21,
  ANIM_STATE_SWIM_STRAFE_LEFT = 22,
  ANIM_STATE_SWIM_STRAFE_RIGHT = 23,
  ANIM_STATE_SWIM_BACKWARDS = 24,
  ANIM_STATE_KNEEL = 25,
  ANIM_STATE_RISE = 26,
  ANIM_STATE_WOUND = 27,
  ANIM_STATE_CRITICALWOUND = 28,
  ANIM_STATE_STUN = 29,
  ANIM_STATE_ATTACK_HIT = 30,
  ANIM_STATE_ATTACK_READY = 31,
  ANIM_STATE_ATTACK_MISS = 32,
  ANIM_STATE_ATTACKOFF_HIT = 33,
  ANIM_STATE_ATTACKOFF_MISS = 34,
  ANIM_STATE_PARRY = 35,
  ANIM_STATE_DODGE = 36,
  ANIM_STATE_SPELLPRECAST = 37,
  ANIM_STATE_SPELLCAST = 38,
  ANIM_STATE_NPC_OBSOLETE = 39,
  ANIM_STATE_BLOCK = 40,
  ANIM_STATE_JUMPING = 41,
  ANIM_STATE_JUMP_LANDING = 42,
  ANIM_STATE_FALLING = 43,
  ANIM_STATE_LOOTBEGIN = 44,
  ANIM_STATE_LOOTEND = 45,
  ANIM_STATE_EMOTE = 46,
  ANIM_STATE_SPELLIMPACT = 47,
  ANIM_STATE_MOUNTED = 48,
  ANIM_STATE_SPECIALMOUNTANIM = 49,
  ANIM_STATE_SITDOWN = 50,
  ANIM_STATE_SITTING = 51,
  ANIM_STATE_SITUP = 52,
  ANIM_STATE_SLEEPDOWN = 53,
  ANIM_STATE_SLEEPING = 54,
  ANIM_STATE_SLEEPUP = 55,
  ANIM_STATE_SITCHAIRLOW = 56,
  ANIM_STATE_SITCHAIRMEDIUM = 57,
  ANIM_STATE_SITCHAIRHIGH = 58,
  ANIM_STATE_KNEELDOWN = 59,
  ANIM_STATE_KNEELING = 60,
  ANIM_STATE_KNEELUP = 61,
  ANIM_STATE_CHANNELSPELL = 62,
  ANIM_STATE_SPELLAURA = 63,
  NUM_ANIMSTATES = 64,
  ANIM_STATE_FIRST_STRAFE = ANIM_STATE_STRAFE_WALK_LEFT,
  ANIM_STATE_LAST_STRAFE = ANIM_STATE_DIAG_BACKWARDS_RIGHT,
  INVALID_ANIM_STATE = -1
};

enum WORLDTEXTMISSTYPE {
  WORLDTEXTMISS_EVADED = 0,
  WORLDTEXTMISS_DODGED = 1,
  WORLDTEXTMISS_PARRIED = 2,
  WORLDTEXTMISS_BLOCKED = 3,
  WORLDTEXTMISS_DEFLECTED = 4,
  WORLDTEXTMISS_IMMUNE = 5,
  WORLDTEXTMISS_TEMPIMMUNE = 6,
  WORLDTEXTMISS_PHYSICAL = 7,
  WORLDTEXTMISS_RESIST = 8,
  WORLDTEXTMISS_ABSORBED = 9,
  WORLDTEXTMISS_NUMTYPES = 10
};

enum BLOODSPURTLOCATION {
  BLOODSPURT_FRONT = 0,
  BLOODSPURT_BACK = 1,
  NUM_BLOODSPURTLOCATIONS = 2
};

enum BLOODSPURTSIZES {
  BLOODSPURT_SMALL,
  BLOODSPURT_LARGE,
  NUM_BLOODSPURTSIZES
};

enum UNITEFFECTATTACHPPOINT {
  UNITEFFECT_ATTACHBASE = 0,
  UNITEFFECT_ATTACHHEAD = 1,
  UNITEFFECT_ATTACHLEFTHAND = 2,
  UNITEFFECT_ATTACHRIGHTHAND = 3,
  UNITEFFECT_ATTACHNONE = 4,
  UNITEFFECT_ATTACHBREATH = 5,
  UNITEFFECT_ATTACHCHEST = 6,
  UNITEFFECT_ATTACHSPECIAL1 = 7,
  UNITEFFECT_ATTACHSPECIAL2 = 8,
  UNITEFFECT_ATTACHSPECIAL3 = 9,
  UNITEFFECT_ATTACHCHESTBLOODBACK = 10,
  UNITEFFECT_ATTACHCHESTBLOODFRONT = 11,
  NUM_UNITEFFECTATTACHPOINTS = 12,
  UNITEFFECT_INVALID = -1
};

enum GEOCOMPONENTLINKS {
  ATTACH_SHIELD = 0,
  ATTACH_HANDR = 1,
  ATTACH_HANDL = 2,
  ATTACH_ELBOWR = 3,
  ATTACH_ELBOWL = 4,
  ATTACH_SHOULDERR = 5,
  ATTACH_SHOULDERL = 6,
  ATTACH_KNEER = 7,
  ATTACH_KNEEL = 8,
  ATTACH_HIPR = 9,
  ATTACH_HIPL = 10,
  ATTACH_HELM = 11,
  ATTACH_BACK = 12,
  ATTACH_SHOULDERFLAPR = 13,
  ATTACH_SHOULDERFLAPL = 14,
  ATTACH_TORSOBLOODFRONT = 15,
  ATTACH_TORSOBLOODBACK = 16,
  ATTACH_BREATH = 17,
  ATTACH_PLAYERNAME = 18,
  ATTACH_UNITEFFECT_BASE = 19,
  ATTACH_UNITEFFECT_HEAD = 20,
  ATTACH_UNITEFFECT_SPELLLEFTHAND = 21,
  ATTACH_UNITEFFECT_SPELLRIGHTHAND = 22,
  ATTACH_UNITEFFECT_SPECIAL1 = 23,
  ATTACH_UNITEFFECT_SPECIAL2 = 24,
  ATTACH_UNITEFFECT_SPECIAL3 = 25,
  ATTACH_SHEATH_MAINHAND = 26,
  ATTACH_SHEATH_OFFHAND = 27,
  ATTACH_SHEATH_SHIELD = 28,
  ATTACH_PLAYERNAMEMOUNTED = 29,
  ATTACH_LARGEWEAPONLEFT = 30,
  ATTACH_LARGEWEAPONRIGHT = 31,
  ATTACH_HIPWEAPONLEFT = 32,
  ATTACH_HIPWEAPONRIGHT = 33,
  ATTACH_TORSOSPELL = 34,
  ATTACH_HANDARROW = 35,
  NUM_ATTACH_SLOTS = 36,
  ATTACH_NONE = -1
};

enum QUEST_GIVER_STATUS {
  QUEST_GIVER_NONE = 0,
  QUEST_GIVER_TRIVIAL = 1,
  QUEST_GIVER_FUTURE = 2,
  QUEST_GIVER_REWARD = 3,
  QUEST_GIVER_QUEST = 4,
  QUEST_GIVER_NUMITEMS = 5
};

enum INTERACTICONTYPE {
  INTERACTICON_NONE = 0,
  INTERACTICON_NORMAL = 1,
  INTERACTICON_COMPLETION = 2,
  INTERACTICON_FUTURE = 3,
  INTERACTICON_TAXINODE = 4,
  INTERACTICON_BINDER = 5,
  INTERACTICON_NUMITEMS = 6
};

enum TALKANIMATION {
  TALKANIM_TALK = 0,
  TALKANIM_QUESTION = 1,
  TALKANIM_EXCLAMATION = 2,
  TALKANIM_SHOUT = 3,
  TALKANIM_LAUGH = 4,
  TALKANIM_NUMTALKANIMS = 5
};


enum VIRTUAL_MONSTER_SLOT {
  VIRTUAL_MONSTER_SLOT_MAINHAND = 0,
  VIRTUAL_MONSTER_SLOT_OFFHAND = 1,
  VIRTUAL_MONSTER_SLOT_RANGED = 2,
  NUM_VIRTUAL_MONSTER_SLOTS = 3
};

extern const VIRTUAL_MONSTER_SLOT g_monsterHands[NUMHANDS];

enum WEAPONSWING_SOUNDTYPES {
  WEAPONSWING_LIGHT = 0,
  WEAPONSWING_MEDIUM = 1,
  WEAPONSWING_HEAVY = 2,
  NUM_WEAPONSWINGSOUNDTYPES = 3,
  WEAPONSWING_UNUSED = -1
};
class CreatureStats_C;
class CGNamePlateFrame;
class CGWorldFrame;
class CSimpleTexture;
class CreatureDisplayInfoExtraRec;
class CreatureSoundDataRec;
class UnitBloodLevelsRec;
class ItemDisplayInfoRec;
class ItemVisualsRec;
class ItemStats;
class SpellRec;
class SpellVisualRec;
class SpellVisualKitRec;
class SpellVisualEffectNameRec;
class SkillLineAbilityRec;
class CGUnit_C;
struct HTEXCOMPONENT__;
typedef HTEXCOMPONENT__ *HTEXCOMPONENT;
struct ACTIVEAURAINFO;
struct ANIMENDDATA {
  WOWGUID         unit;
  ANIMENUMERATION animID;
};
NODEDECL(IMPACTEFFECTDESC) {
  WOWGUID                  victim;
  WOWGUID                  attacker;
  const SpellVisualKitRec *impactKit;
  int                      spellID;

  IMPACTEFFECTDESC() : victim(0), impactKit(NULL), spellID(0) {
  }
  IMPACTEFFECTDESC(const IMPACTEFFECTDESC &);
  ~IMPACTEFFECTDESC();
  void Set(WOWGUID a, WOWGUID v, const SpellVisualKitRec *i, int s);
};
struct ANIMQUEUENODE;
struct ATTACKROUNDINFO;
struct BLOODSPLATNODE;

enum NPCSOUNDS {
  NPCSOUND_HELLO = 0,
  NPCSOUND_GOODBYE = 1,
  NPCSOUND_PISSED = 2,
  NPCSOUND_ACK = 3,
  NUM_NPCSOUNDS = 4
};
struct QUESTGIVEREMOTENODE {
  QUESTGIVEREMOTENODE() : delay(0), emoteID(0) {
  }

  UINT delay;
  UINT emoteID;
};
struct LightningObject;
struct FishingLineObject;

struct DEBUGHITROLLINFO {
  ATTACKROUNDINFO attackInfo;
  UINT            attackFlags;
  float           range;

  DEBUGHITROLLINFO() : attackFlags(0), range(0.0f) {
  }
  DEBUGHITROLLINFO(const DEBUGHITROLLINFO &);
};

enum PUREMOUNTFADEMODE {
  PUREMOUNTFADE_IN = 0,
  PUREMOUNTFADE_OUT = 1
};

NODEDECL(SPELLEFFECTDESC) {
  const SpellVisualKitRec *kitPtr;

  ~SPELLEFFECTDESC() {
    ClearLightningObjects();
  }
  SPELLEFFECTDESC();
  void ClearLightningObjects();

  NTempest::CImVector      color;
  float                    scale;
  UINT                     startTime;
  UINT                     fadeInTime;
  UINT                     fadeOutTime;
  UINT                     endTime;
  UINT                     curTime;
  float                    period;
  int                      standAnim;
  int                      walkAnim;
  bool                     isOneShot;
  LightningObject         *lightningObjs[3];

  float CalcScalar();
};

enum SPELLPROC_ACTION {
  SPELLPROCADD = 0,
  SPELLPROCREMOVE = 1,
  SPELLPROCREFRESH = 2,
  SPELLPROCUPDATE = 3
};

enum EMOTESPECPROCS {
  EMOTESPECPROC_NONE = 0,
  EMOTESPECPROC_STANDSTATEHANDLER = 1,
  EMOTESPECPROC_EMOTESTATEHANDLER = 2,
  EMOTESPECPROC_NUMSPECPROCS = 3
};

struct ATTACHMENTMODELINFO {
  HMODEL model;
  int    attachmentPoint;
  int    currentLink;

  ATTACHMENTMODELINFO() : model(NULL), attachmentPoint(0), currentLink(-1) {
  }
  ~ATTACHMENTMODELINFO() {
    FATALASSERT(!model);
  }
  void ClearAttachmentFromModel(HMODEL charModel, HMODEL paperDollModel);
};

struct ACTIVEATTACHMENTINFO {
  int                       inventoryType;
  int                       flags;
  int                       invSlot;
  int                       sheathAttachmentSlot;
  const ItemDisplayInfoRec *displayInfo;
  const ItemVisualsRec     *enchantmentVisual;
  ATTACHMENTMODELINFO       modelInfo[2];

  void Clear();
  ~ACTIVEATTACHMENTINFO() {
    Clear();
  }
  ACTIVEATTACHMENTINFO() : inventoryType(0), flags(0), invSlot(-1), sheathAttachmentSlot(-1), displayInfo(NULL), enchantmentVisual(NULL) {
  }
  void Hide(CGUnit_C *unitPtr, HMODEL charModel, HMODEL paperDollModel, bool hide);
  void ClearAttachmentFromModel(HMODEL charModel, HMODEL paperDollModel);
};

enum UNITSOUNDTYPE {
  UNITSOUNDTYPE_EXERTION = 0,
  UNITSOUNDTYPE_EXERTIONCRITICAL = 1,
  UNITSOUNDTYPE_INJURY = 2,
  UNITSOUNDTYPE_INJURYCRITICAL = 3,
  UNITSOUNDTYPE_DEATH = 4,
  UNITSOUNDTYPE_STUN = 5,
  UNITSOUNDTYPE_STAND = 6,
  UNITSOUNDTYPE_DEATHTHUD = 7,
  UNITSOUNDTYPE_FOOTFALL = 8,
  UNITSOUNDTYPE_AGGRO = 9,
  UNITSOUNDTYPE_WINGFLAP = 10,
  UNITSOUNDTYPE_ALERT = 11,
  UNITSOUNDTYPE_INJURYCRUSHINGBLOW = 12,
  UNITSOUNDTYPE_WINGGLIDE = 13,
  UNITSOUNDTYPE_JUMPSTART = 14,
  UNITSOUNDTYPE_JUMPEND = 15,
  NUM_UNITSOUNDTYPES = 16
};

enum AI_REACTION {
  AI_REACT_ALERT = 0,
  AI_REACT_FRIENDLY = 1,
  AI_REACT_HOSTILE = 2,
  AI_REACT_AFRAID = 3,
  NUM_AI_REACTIONS = 4
};


enum SHEATHEREASONS {
  SHEATHE_PLAYEREXPLICIT = 0,
  SHEATHE_SPELLS = 1,
  SHEATHE_STANDSTATE = 2,
  SHEATHE_BASEANIM = 3,
  SHEATHE_TORSOANIM = 4,
  SHEATHE_RANGED = 5,
  SHEATHE_TALKEMOTE = 6,
  SHEATHE_PRECAST = 7,
  SHEATHE_CHANNELLING = 8,
  SHEATHE_NUMREASONS = 9
};

enum UNIT_REACTION {
  UNIT_REACTION_HATED = 0,
  UNIT_REACTION_HOSTILE = 1,
  UNIT_REACTION_UNFRIENDLY = 2,
  UNIT_REACTION_NEUTRAL = 3,
  UNIT_REACTION_AMIABLE = 4,
  UNIT_REACTION_FRIENDLY = 5,
  UNIT_REACTION_REVERED = 6,
  NUM_UNIT_REACTIONS = 7
};

enum TRACKTYPE {
  TRACKTYPE_SPELLPRECAST = 0,
  TRACKTYPE_SPELLCHANNEL = 1,
  TRACKTYPE_FOLLOW = 2,
  TRACKTYPE_NUMTRACKTYPES = 3
};

struct AuraVisual {
  AuraVisual() : flags(0) {
  }
 private:
  int  flags;
  UINT spellID;
  UINT effectID;
  union {
    HMODEL theModel;
    HWORLDOBJECT obj;
  };

 public:
  void SetSpellID(UINT id) {
    spellID = id;
  }
  UINT GetSpellID() const {
    return spellID;
  }
  bool HasArt() const {
    return flags & 1;
  }
  bool IsWorldModel() const {
    return flags & 2;
  }
  UINT GetEffect() {
    return effectID;
  }
  void SetEffect(UINT effect) {
    effectID = effect;
  }
  HMODEL Model() const {
    return theModel;
  }
  void Clear();
  void Set(AuraVisual &visual) {
    Clear();
    flags = visual.flags;
    spellID = visual.spellID;
    effectID = visual.effectID;
    if (visual.flags & 2) {
      obj = visual.obj;
      visual.obj = 0;
    } else {
      theModel = visual.theModel;
      visual.theModel = NULL;
    }
    visual.flags &= ~1;
  }
  void SetModel(HMODEL model);
  void SetWorldObject(HWORLDOBJECT object);
  void SetPermanent(bool permanent) {
    if (permanent) {
      flags |= 4;
    } else {
      flags &= ~4;
    }
  }
  HMODEL GetModel();
};

NODEDECL(ACTIVEAURAINFO) {
  int                      auraSlot;
  const SpellVisualKitRec *stateKitRec;

  ACTIVEAURAINFO() {
  }
  ACTIVEAURAINFO(const ACTIVEAURAINFO &);
  ~ACTIVEAURAINFO() {
  }
};



class CGUnit_C : public CGObject_C, public CGUnit {
  friend BOOL OnUpdateInventoryComponent(WOWGUID guid, UINT offset, UINT bytes, LPCVOID prevValue, LPVOID param);
  friend class CGInputControl;
  friend class CGObject_C;
  friend class CGPlayer_C;
  friend struct ACTIVEATTACHMENTINFO;
  friend BOOL UnitHealthUpdateHandler(WOWGUID unit, UINT offset, UINT bytes, LPCVOID oldValue, LPVOID param);
  friend BOOL OnUnitCombatEvent(LPVOID param, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  friend void SetPortraitTexture(CSimpleTexture *texture, const CGUnit_C *unit);
  friend void CreatureQueryCallback(int id, const WOWGUID &guid, LPVOID arg, bool granted);
  friend BOOL UnitModeUpdateHandler(WOWGUID guid, UINT offset, UINT bytes, LPCVOID oldValue, LPVOID param);
  friend BOOL OnQuestUpdate(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  friend void UnitCombatLogUnitDead(WOWGUID unit);
  friend void MovementFixOutOfBoundsUnit(WOWGUID guid);

 public:
  CGUnit_C(DWORD *storage, DWORD eventTime, CClientObjCreate *init);
  ~CGUnit_C();
  void InitializeExtendedDisplay();

  void         SetStorage(DWORD *storage);
  void         PostInit(const CClientObjCreate &init);
  void         PostMovementUpdate(const CClientMoveUpdate &update);
  virtual void Disable(int shutdown);
  virtual void Reenable();
  virtual void PostReenable();
  void         UpdateUnitCollisionBox(HMODEL model, LPCSTR modelFileName);
  virtual BOOL IsSolidSelectable() const {
    return TRUE;
  }
  virtual BOOL IsSolidCollidable() const {
    return FALSE;
  }
  virtual BOOL CanHighlight() const;
  virtual BOOL CanBeTargetted() const {
    return CanHighlight();
  }
  virtual void OnLeftClick();
  virtual void OnRightClick();

  virtual LPCSTR GetObjectName() const {
    return GetUnitName();
  }
  void SetCreatureStats(const CreatureStats_C *stats);

 protected:
  virtual BOOL ShouldFadeIn() const {
    return !(m_unit->flags & 2);
  }
  void         UpdateUnitAlpha();

 public:
  bool IsClientControlled() const {
    return IsPossessed() || (IsA(ID_PLAYER) && !IsCharmed() && !IsClientLocked() && !IsDisconnected());
  }

  static void Initialize();
  static void Shutdown();
  void        UnitInitializeModel(HMODEL model);
  void        UnitInitializeMountModel(HMODEL model);
  void        UnitUninitializeModel(HMODEL model);
  static void PostShutdown();
  static void NamePlateShow(int show);
  static void RemoveAllNamePlates();
  static void UpdateUnitNameplates(CGWorldFrame *worldFrame);
  static void ResortAllUnitNameplates(CGWorldFrame *worldFrame);

  virtual void      GetAFKText(char *buffer, int) const { buffer[0] = '\0'; }
  virtual void      GetDNDText(char *buffer, int) const { buffer[0] = '\0'; }
  virtual void      GetGMText(char *buffer, int) const { buffer[0] = '\0'; }
  int             GetCreatureType() const;
  void            SetLocalTarget(WOWGUID target);
  virtual WOWGUID GetLocalTarget() const { return m_targetUnit; }
  void              HandleAnimEvent(LPCSTR eventName, const NTempest::C3Vector &pos);
  void              HandleMountedAnimEvent(LPCSTR eventName, const NTempest::C3Vector &pos);
  virtual void      HandleSpellEventSound() {}
  virtual void      CombatLoggingFlagChanged() {}
  virtual WOWGUID GetUnitBeingLooted() const { return 0; }
  BOOL              CanBeLooted(DWORD currentTime) const;
  static void       SetActiveMover(const WOWGUID &guid);

  static WOWGUID GetActiveMover() {
    return m_activeMover;
  }

 protected:
  static WOWGUID m_activeMover;

 public:
  virtual NTempest::C3Vector GetPosition() const {
    return m_move.GetPosition();
  }
  virtual void GetPosition(NTempest::C3Vector &vec) const {
    vec = m_move.GetPosition();
  }
  virtual float GetFacing() const {
    return m_move.GetFacing();
  }
  virtual NTempest::C3Vector GetGroundNormal() const {
    return CGUnit::GetGroundNormal();
  }
  float                      GetBoundingRadius() const;
  bool                       IsTurningState() const;
  void                       SetMirrorHandlers();
  void                       UnsetMirrorHandlers();
  BOOL                       OnMoveEvent(NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  void                       OnMonsterMove(DWORD eventTime, CDataStore *msg);
  BOOL                       OnForceMoveChange(DWORD eventTime, NETMESSAGE msgID, CDataStore *msg);
  void                       OnMoveStopLocalNoUpdate(DWORD eventTime);
  void                       OnStrafeStartLocalNoUpdate(DWORD eventTime, int left);
  void                       OnStrafeStopLocalNoUpdate(DWORD eventTime);
  void                       OnSetRunModeLocalNoUpdate(DWORD eventTime, int run);
  void                       OnSetFacingLocalNoUpdate(DWORD eventTime, float facing);
  void                       OnSetFacingGUIDLocalNoUpdate(DWORD eventTime, const WOWGUID &guid);
  void                       OnTeleportLocalNoUpdate(DWORD eventTime, const NTempest::C3Vector &position, float facing);
  void                       OnTeleportNoUpdate(DWORD eventTime, const NTempest::C3Vector &position, float facing);
  void                       OnEnableCollisionLocalNoUpdate(DWORD eventTime);
  void                       OnDisableCollisionLocalNoUpdate(DWORD eventTime);
  void                       OnToggleCollisionLocal(DWORD eventTime);
  void                       OnPendingMoveStateChange(NETMESSAGE msgId);
  void                       OnCollideFalling(DWORD eventTime);
  void                       OnCollideFallLand(DWORD eventTime);
  void                       BuildMovementUpdate(NETMESSAGE messageId, CDataStore *msg) const;
  void                       SendMovementUpdate(NETMESSAGE messageId);
  void                       UpdateSmoothFacing();
  float                      GetSmoothFacing() const;
  float                      GetRawSmoothFacing() const {
    return m_smoothFacing;
  }
  void        SetSmoothFacing(float facing);
  void        UpdateSwimmingStatus(DWORD eventTime, int inWater, float depth);
  void        SendRedirectionMessage();
  static void StopMoveHeartbeatTimer();
  static void StartMoveHeartbeatTimer();

 protected:
  void UpdateDisplayFacing();
  BOOL ShouldShuffle() const;

 public:
  float        GetDisplayFacing() const;
  void         OnRestoreHealth();
  void         UpdateMoveInfo(DWORD eventTime, const CClientMoveUpdate &update);
  void         SetClientInitData(DWORD eventTime, const CClientObjCreate &init, bool partialUpdateOfActivePlayer);
  void         PostSetClientInitData(const CClientMoveUpdate &update);
  BOOL         IsWalking() const;
  virtual void GetWorldMatrix(NTempest::C34Matrix *worldMatrix) const;

 protected:
  void GetSwimMatrix(NTempest::C34Matrix *worldMatrix) const;

 public:
  void                OnAttackSwing(WOWGUID victimGUID, UINT clientTimeStamp);
  virtual void        StopAttack();
  virtual void        OnAttackStart(WOWGUID victim);
  virtual void        OnAttackStop(WOWGUID previousTarget, int nowDead);
  virtual void        OnDeath();
  void                SaveQuestAddItemMessage(int killed, int needed);
  void                ProcessQuestItemMessages();
  bool                DoNotLogDeath() const;
  void                AdjustVictimState(ATTACKROUNDINFO *roundInfo);
  MISS_REASON         AdjustVictimState(MISS_REASON reason);
  virtual void        OnDeathAnimate();
  void                InitializeResEffectModel();
  void                ClearResEffectModel();
  void                AttachResEffectModel();
  void                DetatchResEffectModel();
  void                ShowPlayerXPGained();
  virtual void        OnGetAttacked(WOWGUID attacker) {
  }
  virtual void        OnBadAttackFacing(WOWGUID victimGUID);
  virtual void        OnBadAttackTarget(WOWGUID victim) {}
  virtual void        OnBadAttackPosition(WOWGUID victimGUID, float range);
  virtual void        OnNotStanding(WOWGUID victim) {}
  void                OnEncounter(AI_REACTION reaction);
  void                QueueBloodSplat(BLOODSPURTLOCATION linkPoint);
  void                HandleBloodPool(UINT currentTime);
  BOOL                HasBloodRec() const;
  const UnitBloodRec *GetBloodRecord();
  void                AddBloodPool();
  void                RemoveBloodPool();
  virtual void        UnitHit(VICTIMSTATES, WOWGUID) {}
  void                GetResistanceAndBuffs(int r, int &realResistance, int &effectiveResistance, int &buffPositive, int &buffNegative) const;
  BOOL                IsUnderWater() const;
  void                SetForcedAnimation(LPCSTR string);
  void                ResetForcedAnimation();
  void                ForceUpdateBaseAnimation();
  void                SetVictimAnimation(VICTIMSTATES newState, int unitDead, int criticalHit, UINT victimRoundDuration, int processNow);
  bool                QueueVictimAnim(VICTIMSTATES newState, int unitDead, int criticalHit, UINT victimRoundDuration);
  WOWGUID IsAttacking() const {
    return m_combat.IsAttacking();
  }
  WOWGUID      IsAttackingNow() const;
  void         ClearAttackSent();
  virtual void OnAttackerStateChange(const ATTACKROUNDINFO &roundInfo);
  virtual void HandleMirrorTimerDamage(const MIRRORTIMERDAMAGE &log);
  void         DoVictimFeedback(const ATTACKROUNDINFO *roundInfo, int showAnimation);
  void         ShowWorldText(const ATTACKROUNDINFO *roundInfo);
  void         PerformSpellProcImpact(int spell);
  void         AddVictimDeathHold(CGUnit_C *victimPtr);
  void         SetMeleeDeathHold(const CGUnit_C *victimPtr);
  void         ClearMeleeDeathHold();

 private:
  void PrintAttackSeqErrorMsg(UINT sequence, UINT fallBack) const;

  int     m_questCountKilled;
  int     m_questCountNeeded;
  HMODEL  m_resEffectModel;
  WOWGUID m_meleeTargetDeathHold;
  int     m_precastSheatheHoldTimer;

 protected:
  virtual BOOL   QueueAnim(ANIMQUEUETYPE type, const ATTACKROUNDINFO *roundInfo);
  ANIMQUEUENODE *ProcessAnimQueue();
  void           PurgeAnimNodes(bool doNotProcess);
  virtual void   ProcessDiscardedAnim(ANIMQUEUENODE *node, bool doNotProcess);
  virtual void   ProcessAnim(ANIMQUEUENODE *node);
  ANIMQUEUENODE *GetNewAnimNode(int leaveUnlinked);
  void           RecycleAnimNode(ANIMQUEUENODE *node);
  void           CheckPendingVictimFeedback();
  void           CheckPendingMissileRelease(const NTempest::C3Vector *position);

 public:
  virtual void PlayUnitSound(UNITSOUNDTYPE soundType, int alwaysPlay) const;
  virtual void PlayFoleySound() const;
  void         PlayParrySound(bool ignoreMainHand, const ATTACKROUNDINFO *roundInfo, const NTempest::C3Vector &position) const;
  void         PlayImpactSound(WOWGUID attacker, int criticalHit, COMBATHAND hand) const;
  void         PlayCustomAttackSound(int sound, const NTempest::C3Vector &position);
  void         SetCustomAttackSound(int sound, const NTempest::C3Vector &position);
  void         PlayDeathThud() const;
  void         PlaySplashSound(const NTempest::C3Vector &position);

 protected:
  virtual UINT GetImpactType() const;

  int                m_customAttackSound;
  NTempest::C3Vector m_customAttackPosition;
  UINT               m_splashSoundID;

 public:
  const VirtualItemInfo         *GetParryingItem(bool ignoreMainHand) const;
  virtual const VirtualItemInfo *GetDefendingItem() const;
  const VirtualItemInfo         *GetAttackingWeapon(COMBATHAND hand) const;
  bool                           GetWeaponSwingType(bool mainHand, WEAPONSWING_SOUNDTYPES &type);
  virtual void                   PlayDeathThudCameraShake() const;
  int                            GetUnitSize() const;
  void                           PlayStandSound() const;
  void                           WoundAnimEndHandler();
  void                           DodgeAnimEndHandler();
  void                           AttackAnimEndHandler();
  virtual void                   LootAnimEndHandler();
  void                           DeathAnimEndHandler();
  void                           NPCAnimEndHandler();
  void                           RangedWeaponAnimEndHandler();
  void                           ThrowAnimEndHandler();
  BOOL                           JumpTakeOffFinishedHandler();
  BOOL                           JumpLandFinishedHandler();
  void                           GenericAnimEndHandler(ANIMENUMERATION animID, LPVOID param);
  void                           InstallSeqEndHandler(HMODEL model, UINT animID);
  virtual void                   RestoreUnit();
  virtual LPCSTR                 GetModelFileName() const;
  virtual void                   UpdateBaseAnimation(UINT flags);
  void                           UpdateBaseAnimation(UINT newState, UINT flags);
  void                           UpdateMountAnimation(UINT newState, UINT flags);
  bool                           BaseAnimLocksHead() const;
  bool                           TorsoAnimLocksHead() const;
  bool                           TorsoAnimOverridesBase() const;
  bool                           UnitHeadLocked() const;
  virtual void                   StartSpellFizzleTimer(int spellID, UINT castingTime, int animSet);
  void                           SpellDelayed(int delay);
  void                           StopSpellFizzleTimer(int spellID, BYTE status);
  void                           StopRangedAttackPrecast();
  void                           EndSpellEffects(BYTE status);
  void                           MaybeSaveChannelSpellTargets(int spellID, const TSStackArray<WOWGUID> &targets);
  bool                           CheckAndReportSpellInhibitFlags(const SpellRec *spell, const CGItem_C *item);
  void                           PendingPrecastInterrupt(int spellID);
  void StoreSpellMissileEffect(
      const WOWGUID            &target,
      const NTempest::C3Vector &destination,
      float                     speed,
      UINT                      ammoDisplayID,
      int                       inventoryType,
      const SpellVisualRec     *rec,
      bool                      hits,
      MISS_REASON               reason,
      UINT                      spellID,
      bool                      wasProc
  );

  void                 PlaySpellLoopedSound(int soundID);
  virtual void         SetTorsoAnimState(UINT newState);
  virtual void         SetBaseAnimState(UINT newState);
  void                 SetBaseAnim(UINT newAnim);
  void                 SetTorsoAnim(UINT newAnim);
  int                  SetTorsoAnimation(UINT state, DWORD duration, UINT flags);
  BOOL                 ClearTorsoAnimation(UINT flags);
  BOOL                 IsPreemptableWoundAnimState(UINT state);
  BOOL                 IsAttackAnimState(UINT state);
  BOOL                 ShouldDelayLevelupAnim();
  BOOL                 ShouldDelayLevelupAnim(UINT state);
  static bool          FactionHasReputation(int faction);
  int                  GetFactionTemplate() const;
  UNIT_REACTION        UnitReaction(const CGUnit_C *unit) const;
  static UNIT_REACTION UnitReaction(int factionID, const CGUnit_C *unit, int trueSight);
  bool                 IsFriend(const CGUnit_C *unit) const;
  bool                 IsPeaceful(const CGUnit_C *unit) const;
  bool                 IsEnemy(const CGUnit_C *unit) const;
  bool                 CanAssist(const CGUnit_C *unit) const;
  bool                 CanInteract(const CGUnit_C *unit) const;
  bool                 CanInteract(const CGGameObject_C *object) const;
  bool                 CanAttack(const CGUnit_C *unit) const;
  bool                 CanAttackNow(const CGUnit_C *unit) const;
  bool                 CanCooperate(const CGUnit_C *unit) const;
  bool                 IsUnitInGroup(const CGUnit_C *unit) const;
  BOOL                 IsStunned() const;
  BOOL                 IsPacified() const;
  BOOL                 IsDisarmed() const;
  BOOL                 IsPlayingDeathAnim() const;
  BOOL                 IsPlayingLayDownAnim() const;
  BOOL                 IsPlayingSleepAnim() const;
  BOOL                 IsPlayingGetUpAnim() const;
  void                 UpdateDisplay(DWORD now);
  void                 CheckRendering();
  void                 OnStopRender();
  void                 LookAtTarget();

 private:
  void LookAtTarget(CGUnit_C *target);

 public:
  void UpdateLookAtTarget();
  void SetDead();

 private:
  void RemoveObjectLookAt();
  void ApplyObjectCameraSpaceLookAt(const NTempest::C3Vector &target);

  UINT m_disengageLookAtTimer;

 protected:
  UINT  GetAnimationState();
  int   PlayBaseAnimation(int newAnimState, int newAnim, int forceNoFidget, bool &checkImpacts);
  void  ApplyStrafeRotation(UINT newState);
  void  SetStrafeRotation();
  BOOL  SetTorsoSequence(float timeScale, int flags);
  float GetAnimTimeScale(UINT sequence, UINT duration, UINT flags);
  void  StoreSequenceEndCallbacks(int anim);
  void  ProcessAnimEndCallbacks();
  void  ClearAnimCallbackData();

  TSGrowableArray<ANIMENDDATA> m_animEndCallbackList;
  ANIMENDDATA                 *m_callbackList[135];

  void               ShowBloodSpurt(CGUnit_C *attacker, int crushingBlow);
  BLOODSPURTLOCATION DetermineBloodLinkPoint(CGUnit_C *attacker);

 public:
  BOOL               SetBlock(UINT i, DWORD data);
  void               SetData(LPCVOID data, UINT bytes);
  static UINT        OffsetOf(OBJECT_TYPE_ID type);
  BOOL               HasInteractIcon();
  void               RefreshInteractIcon();
  void               RemoveInteractIcon();
  void               UpdateInteractIcon(QUEST_GIVER_STATUS status);
  void               UpdateInteractIcon(INTERACTICONTYPE which);
  QUEST_GIVER_STATUS GetQuestGiverStatus();
  void               SetQuestGiverStatus(QUEST_GIVER_STATUS status);
  void               EnableWeaponTrail(const NTempest::CImVector &color, int fadeOutRate, UINT duration);
  BOOL               GetDebugStateInfo(ATTACKROUNDINFO *attackInfo);
  void               SetDebugHitRolls(const ATTACKROUNDINFO &info);
  void               ClearDebugFlags() {
    m_hitInformation.attackFlags = 0;
  }
  void               SetUnitBadFacing();
  BOOL               IsBadFacing();
  BOOL               IsDeathFlagSet() const {
    return (m_animFlags & 0x2000) != 0;
  }
  void RemoveForceDisplayFacingFlag();
  void DetermineReadySequence(bool forceNormal);
  void UpdateReadyAnim(const ItemStats *stats);
  UINT GetRunSequence() const;
  UINT GetStopSequence() const;
  UINT GetReadySequence() const {
    FATALASSERT(m_readySequence != 0xffffffff);
    return m_readySequence;
  }
  UINT GetRangedReadySequence() const;
  void AddDeathHold();
  void DelDeathHold();
  UINT GetDeathHolds() const;
  void AddDamageDone(UINT damage, int normalCombatDamage, UINT flags, WOWGUID attacker, int spellID);
  void SpellEventHit();
  bool IsSlotComponented(UINT offset, int ignoreUsingRangedWeapon);
  void ProcessLocalMoveEvent(NETMESSAGE msgId);

 protected:
  void  SetFingersSeq(HMODEL charModel, UINT sequence, UINT startFinger, UINT lastFinger);
  void  ResetFingersSeq(HMODEL charModel, UINT startFinger, UINT lastFinger);
  void  SetHandState(HMODEL model, const VirtualItemInfo *item, UINT startFinger, UINT lastFinger);
  void  SetHandsState(HMODEL model);
  void  OnTeleport(DWORD eventTime, const CMovementStatus &update);
  void  OnMoveStart(DWORD eventTime, const CMovementStatus &update, int forward);
  void  OnMoveStop(DWORD eventTime, const CMovementStatus &update);
  void  OnStrafeStart(DWORD eventTime, const CMovementStatus &update, int left);
  void  OnStrafeStop(DWORD eventTime, const CMovementStatus &update);
  void  OnJump(DWORD eventTime, const CMovementStatus &update);
  void  OnTurnStart(DWORD eventTime, const CMovementStatus &update, int left);
  void  OnTurnStop(DWORD eventTime, const CMovementStatus &update);
  void  OnPitchStart(DWORD eventTime, const CMovementStatus &update, int up);
  void  OnPitchStop(DWORD eventTime, const CMovementStatus &update);
  void  OnSetRunMode(DWORD eventTime, const CMovementStatus &update, int run);
  void  OnSetFacing(DWORD eventTime, const CMovementStatus &update);
  void  OnSetPitch(DWORD eventTime, const CMovementStatus &update);
  void  OnToggleCollision(DWORD eventTime, const CMovementStatus &update);
  void  OnRunSpeedChange(DWORD eventTime, const CMovementStatus &update, CDataStore *msg);
  void  OnWalkSpeedChange(DWORD eventTime, const CMovementStatus &update, CDataStore *msg);
  void  OnSwimSpeedChange(DWORD eventTime, const CMovementStatus &update, CDataStore *msg);
  void  OnTurnRateChange(DWORD eventTime, const CMovementStatus &update, CDataStore *msg);
  void  OnTeleportAck(DWORD eventTime, const CMovementStatus &update);
  void  OnSwimStart(DWORD eventTime, const CMovementStatus &update);
  void  OnSwimStop(DWORD eventTime, const CMovementStatus &update);
  void  OnMoveHeartBeat(DWORD eventTime, const CMovementStatus &update);
  void  InitializeSequenceFlags();
  float DetermineWalkRunTimeScale(int currentState);

 private:
  BOOL SetAttackerAnimation(const ATTACKROUNDINFO *roundInfo, int processNow);
  void AddDamageTimer(WOWGUID attacker, VICTIMSTATES state, int unitDead, UINT duration, float delay, int criticalHit, int crushingBlow);

 public:
  void CheckPendingThrownWeaponReattach(bool force);
  BOOL ShouldReattachThrownWeapon() const;
  void SetReattachThrownWeapon(int reattach);
  UINT GetCurrentBaseAnimState() const {
    return m_currentBaseAnimState;
  }
  UINT GetCurrentTorsoAnimState() const {
    return m_currentTorsoAnimState;
  }
  UINT GetCurrentBaseAnim() const {
    return m_currentBaseAnim;
  }
  UINT GetCurrentTorsoAnim() const;

 protected:
  UINT                        GetFlags() const;
  int                         GotRangedWeaponRelease() const;
  UINT                        ChooseAnimation(UINT state) const;
  int                         CurrentAnimIncludesHit() const;
  UINT                        GetAttackerAnimEx(COMBATHAND hand, const VirtualItemInfo *itemInfo) const;
  UINT                        DetermineAttackerSequence(COMBATHAND hand) const;
  UINT                        DetermineParrySequence() const;
  virtual UINT                DetermineWoundSequence() const;
  const CreatureSoundDataRec *GetSoundData() const;
  const CreatureSoundDataRec *GetMountSoundDataRec() const;

  const CreatureStats_C             *m_stats;
  const CreatureDisplayInfoRec      *m_displayInfo;
  const CreatureDisplayInfoExtraRec *m_displayInfoExtra;
  const CreatureModelDataRec        *m_modelData;
  const CreatureSoundDataRec        *m_soundData;
  const CreatureSoundDataRec        *m_mountedSoundData;
  const UnitBloodLevelsRec          *m_bloodRec;

 public:
  void HandleCombatAnimEvent(LPCSTR eventName, DWORD value, const NTempest::C3Vector &position);

 protected:
  void HandlePlayStandSound(DWORD code, LPCSTR eventName);
  void FootstepAnimEventHit(const NTempest::C3Vector &position, BOOL isLeftFoot);
  void HandleFootstepAnimEvent(const NTempest::C3Vector &position);
  void HandleFootfallAnimEvent(const NTempest::C3Vector &position);
  void PlayFidgetSound(UINT fidgetNumber);
  void SetupFootprints();
  BOOL IsSplashing(const NTempest::C3Vector &position);
  void MarkSwimAnimations();
  void MarkFootstepAnimations(HMODEL model);
  void QueryModelStats();
  void QueryMountModelStats();

 private:
  CGUnit_C &operator=(const CGUnit_C &);

 public:
  static void              InitializeTextureVariations(const CreatureDisplayInfoRec *displayInfo, HMODEL theModel, const CreatureModelDataRec *modelData);
  bool                     SetSpellPreCastingAnimation(ANIMENUMERATION anim);
  bool                     SetSpellCastingAnimation(ANIMENUMERATION anim, UINT castKit, UINT soundID, int shakeID, ANIMENUMERATION &result);
  void                     ClearSpellCastAnimInfo();
  void                     SetSpellImpactKit(const SpellVisualKitRec *impactKit);
  const SpellVisualKitRec *GetRangedSpellAnim(int id, bool castKit);
  void                     HandleCastAnimEvent();
  void                     OnAuraChanged(UINT slot, int previousValue);
  virtual void             OnFlagChanged(UINT oldFlags);

 protected:
  void            SetAuraMirrorHandlers();
  void            UnsetAuraMirrorHandlers();
  void            SetAuraMirrorHandler(UINT slot, int (*handler)(WOWGUID, UINT, UINT, LPCVOID, LPVOID));
  void            UnsetAuraMirrorHandler(UINT slot, int (*handler)(WOWGUID, UINT, UINT, LPCVOID, LPVOID));
  void            RemoveAuraEffect(UINT slot, int previousSpell);
  void            AddAuraEffect(UINT slot, bool startNow);
  void            RemoveAuraVisual(UNITEFFECTATTACHPPOINT attach);
  void            MaybeAttachAura(UNITEFFECTATTACHPPOINT attach, UINT effect, UINT spellID, int priority, bool permanent);
  void            FinishAuraDecays();
  bool            IsSpellAuraAnimActive(int &anim) const;
  bool            IsSpellChannelAnimActive(int &anim) const;
  ACTIVEAURAINFO *FindActiveAuraInfo(int slot);
  void            RefreshAuraVisuals();
  void            AddPendingShapeshiftEffect(int oldSpell);
  void            AddKitAuras(const SpellVisualKitRec *kitRec, const SpellRec *spellRec);
  void            ClearChannelAuraInfo();

  AuraVisual      m_auraVisual[12];
  LISTDECL(ACTIVEAURAINFO, m_activeAuraInfo);
  ANIMENUMERATION m_pendingImpactAnim;

 public:
  void                           UpdateMovementAnimSpeed(int forMount, int currentState);
  virtual BOOL                   GetSelectionHighlightColor(NTempest::CImVector *outPtr) const;
  void                           PerformLevelUpAnim(int force);
  void                           CheckLevelUpAnimFlag(int oldState, int newState);
  virtual const VirtualItemInfo *GetVirtualItem(UINT slot, bool ignoreDisarmFlag) const;
  virtual int                    GetVirtualItemDisplayID(UINT slot) const;
  void                           SetRangedWeaponPullAnim(int duration);
  void                           SetRangedWeaponReleaseAnim();
  void                           ThrownMissileReleased();
  void                           AttachVirtualComponent(UINT slot, bool deferApply);
  void                           AttachVirtualMonsterWeapons();
  void                           VirtualComponentChanged(int slot, int oldValue);
  void                           DetachVirtualComponent(int vslot, bool defer, bool removeRecord);
  void                           SetDebugPathPosition(const NTempest::C3Vector &position);
  void                           RenderDebugPathing();
  void                           InitializeUnitName();
  void                           ShutdownWorldName();
  void                           UpdatePlayerNameWorldText();
  void                           UpdatePlayerNameColor();
  virtual BOOL                   ShouldRenderUnitName(UINT mode) const;
  void                           TriggerPlayerNameUpdate();
  virtual void                   CommitTexture(int force);
  LPCSTR                         GetUnitName() const;
  LPCSTR                         GetUnitTitle() const;
  virtual UINT                   UpdateUnitNameString(UINT localPlayerFlags, UINT otherUnitsFlags, char *buffer, UINT bufferSize) const;
  void                           AddWorldDamageText(UINT damage, int normalCombatDamage);
  void                           AddWorldCritText(UINT damage, int normalCombatDamage);
  void                           AddWorldText(WORLDTEXTMISSTYPE type);
  void                           AddWorldText(MISS_REASON reason);
  void                           AddWorldXPGainText(int xpGain);
  void                           PlayerNameVisibilityChanged(int nameVisible);
  void                           StoreXPGain(int XP);
  virtual void                   OnPickNextStandHandler();
  void                           PickNextRunHandler();
  void                           SpellAnimEndHandler();
  void                           RangedPrecastEndHandler();
  BOOL                           SetCastingSpell(int spellID, bool force, bool precastAnimSuccessful);
  int GetCastingSpell() const {
    return m_castingSpell;
  }
  void               KillSpellLoopedSound();
  void               KillCreatureLoopSound();
  void               InitializeLoopSound();
  UNITEFFECTSPECIALS DetermineBreathEffect(UINT *duration);
  void               BreathHandler(int forceOnMount);
  void               ProcessBreathParticles(int currentTime);
  virtual HMODEL     GetCharacterModel(int *mountedPtr) const;
  HMODEL             GetMountedModel() const;

  HMODEL        DuplicateCharacterModel(UINT flags) const;
  void          ClearMountAnimState();
  void          CreateUnitMount();
  virtual float GetMountScale() const { return 1.0f; }
  void          DestroyUnitMount(int doNotUpdateAnim);
  void          UpdateUnitMountInfo(int immediate, UINT changedFlags);
  int           UnitMountShowing() const;
  HMODEL        GetMountModel();
  void          DestroyFadingMounts();
  void          CreateFadeOutMount();
  void          CreateFadeInMount();
  void          UpdateFadingMountModel(const NTempest::C3Vector &cameraPos, const NTempest::C3Vector &cameraTarg);
  void          OnMountCancelled();
  virtual void  UpdatePlayerName();
  UINT          GetPlayerNameAttachmentPoint();
  virtual void  OnSpecialMountAnim();
  virtual void  OnMount() {}
  virtual void  OnDismount() {}
  void          OnCharmedChanged();
  virtual bool  CanBeMounted() { return true; }
  void          ClearTempCharModel();
  void          SetTempCharModel(HMODEL model);

 protected:
  void GetFootprintInfo(UINT *id, NTempest::C2Vector *size);

  HMODEL m_tempCharModel;

 public:
  virtual BOOL  UpdateModelLoadStatus();
  virtual BOOL  UpdateAttachmentLoadStatus();
  virtual BOOL  UpdateTexComponentLoadStatus();
  virtual BOOL  ShouldRender(DWORD worldStatus);
  virtual void  UpdateRenderFacing();
  virtual float GetRenderFacing() const;
  virtual void  PreRender(int currentTime, float elapsed);
  virtual void  PreAnimate(CGWorldFrame *worldFrame);
  virtual void  PostAnimate(CGWorldFrame *worldFrame);
  virtual void  ObjectPostAnimate(const NTempest::C34Matrix &matrix, const NTempest::C3Vector &cameraPos, const NTempest::C3Vector &cameraTarg);
  virtual void  RenderTargetSelection() const;
  void          BuildSelectionRotMatrix(NTempest::C44Matrix &matrix) const;
  void          SetTexComponentLoaded(int loaded);
  BOOL          IsTexComponentLoaded() const;
  void          ReinitializeWeaponTrails();

 private:
  float GetBaseRadius() const;
  void  UpdateBaseRadius(HMODEL model);
  void  AddUnitNamePlate(CGWorldFrame *worldFrame);
  void  InsertSortedNamePlate(struct NAMEPLATEDESC *desc);
  void  RemoveUnitNamePlate();

 public:
  int  PlayNPCSound(NPCSOUNDS sound, UINT index);
  void OnNPCHello();
  void OnNPCGoodbye();
  void DDADDLOG(WOWGUID guid, LPCSTR string, LPCSTR file, UINT line);
  void DDDELLOG(WOWGUID guid, LPCSTR string, LPCSTR file, UINT line);
  void DDGENLOG(WOWGUID guid, LPCSTR string, LPCSTR file, UINT line);
  void DumpGeneralDeathHoldLog(HSLOG handle, TSGrowableArray<char> *stringBuffer) const;

 protected:
  void DDWRITELOG(LPCSTR buffer);

  TSGrowableArray<char> m_deathHoldBuffer;
  TSGrowableArray<UINT> m_deathHoldBufferIndices;
  int                   m_lastDeathTime;
  int                   m_nextDeathHoldCheckTime;

 public:
  BOOL DisplayInfoNeedsUpdate(int &playerModelChanged, int &wasPlayerModel) const;
  void UpdateDisplayInfo();

 protected:
  virtual void CleanupUnitArtwork(int playerModelChanged, BOOL wasPlayerModel);
  void         RefreshDataPointers();
  virtual void ReinitializeUnitArtwork();
  virtual void PostReinitializeArtwork();

 public:
  void         StandStateChanged(UINT oldState);
  void         NPCFlagChanged(UINT oldNPCFlags);
  virtual void OnStandStateChanged(UINT, UINT) {}
  void         SitSleepAnimEndHandler();
  BOOL         IsPlayingSittingOrStandingAnim() const;
  virtual void ChangeStandState(UINT standState);
  int          PlayEmoteAnimation(UINT emoteID, int flags);
  void         RequestTalkEmote(TALKANIMATION talkAnim);
  UINT         GetEmoteAnimation(UINT emoteID) const;
  virtual void SetEmoteState(UINT emoteID) {}
  void         SetEmoteQueue(TSStackArray<QUESTGIVEREMOTENODE> &list);
  void         SetEmoteQueue(const QUESTGIVEREMOTENODE *list, UINT num);

 protected:
  int SetEmoteAnimation(UINT emoteID, int flags);

  TSGrowableArray<QUESTGIVEREMOTENODE> m_emoteQueue;

  void ProcessEmoteQueue();
  BOOL EmoteProcType(UINT emoteID, EMOTESPECPROCS &proc) const;

 public:
  void RegisterScript();
  void UnregisterScript();

 protected:
  HMODEL             m_interactIconModel;
  LISTDECL(BLOODSPLATNODE, m_bloodSplatNodes);
  UINT               m_nextAllowableBloodPool;
  LISTDECL(ANIMQUEUENODE, m_animQueue);
  CCombatClient      m_combat;
  ANIMQUEUENODE     *m_currentDamageInfo;
  UINT               m_readySequence;
  UINT               m_animEndTime;
  UINT               m_animBaseDuration;
  UINT               m_animStartTime;
  UINT               m_flags;
  UINT               m_animFlags;
  UINT               m_footprintTextureID;
  UINT               m_terrain;
  NTempest::C2Vector m_footprintSize;
  float              m_footprintParticleScale;
  DEBUGHITROLLINFO   m_hitInformation;
  ANIMENUMERATION    m_spellPrecastingAnim;
  ANIMENUMERATION    m_spellCastingAnim;
  ANIMENUMERATION    m_deferredPrecastAnim;
  int                m_animatingAura;
  UINT               m_emoteID;
  UINT               m_spellCastingEffectKit;
  UINT               m_spellCastingSoundID;
  int                m_spellCastingCameraShakeID;
  MISSILESTRUCT      m_spellMissileStruct;
  float              m_lastSentFacing;
  float              m_lastSentPitch;
  HPLAYERNAME        m_unitNameHandle;
  int                m_accumulatedXPDrop;
  int                m_castingSpell;
  int                m_interruptedSpell;
  int                m_lastSpellCastAnimTime;
  int                m_nextBreath;
  int                m_nextMountBreath;
  int                m_scriptRegistered;
  float              m_displayFacing;

 public:
  enum {
    NUM_SAVED_FACING_DELTAS = 4
  };

 protected:
  float                               m_smoothFacing;
  float                               m_savedFacingDeltas[NUM_SAVED_FACING_DELTAS];
  float                               m_forcedDisplayFacing;
  UINT                                m_deathTime;
  WOWGUID                             m_lastCombatTarget;
  WOWGUID                             m_targetUnit;
  UINT                                m_currentBaseAnimState;
  UINT                                m_currentBaseAnim;
  UINT                                m_currentTorsoAnimState;
  UINT                                m_currentTorsoAnim;
  UINT                                m_currentMountAnimState;
  UINT                                m_currentWoundStartTime;
  UINT                                m_currentWoundAnimDuration;
  UINT                                m_spellFizzleTimer;
  UINT                                m_deathHolds;
  QUEST_GIVER_STATUS                  m_questGiverStatus;
  NTempest::C3Vector                  m_serverLoc;
  TSGrowableArray<NTempest::C3Vector> m_debugPathPoints;
  UINT                                m_numDebugPathNodes;
  Sound                              *m_spellLoopedSound;
  Sound                              *m_creatureLoopSound;
  UINT                                m_mountedFootprintID;
  NTempest::C2Vector                  m_mountedFootprintSize;
  HMODEL                              m_fadingPureMountModel;
  PUREMOUNTFADEMODE                   m_pureMountFadeMode;
  UINT                                m_pureMountFadeStartTime;
  float                               m_fadingMountFacing;
  NTempest::C3Vector                  m_fadingMountPos;
  float                               m_fadingMountScale;
  const NPCSoundsRec                 *m_NPCSoundsRec;
  UINT                                m_lastGlobalClickCount;
  UINT                                m_pissedCount;
  UINT                                m_numNPCPissedSounds;

 public:
  HCHARGEOSET GetGeosetHandle() const;
  HTEXCOMPONENT GetTexComponent() const {
    return m_texComponent;
  }
  BOOL        IsModelComponentable() const;
  UINT        GetDisplayRace() const;
  UINT        GetDisplaySex() const;
  LPCSTR      GetDisplayTextureName() const;
  UINT        SkinVariationID() const;
  UINT        FaceID() const;
  UINT        HairStyleID() const;
  UINT        HairColorID() const;
  UINT        FacialHairID() const;
  const UINT *GetPreferredGeosets() const {
    return m_preferredGeosets;
  }
  UINT GetNumPreferredGeosets() const {
    return sizeof(m_preferredGeosets) / sizeof(m_preferredGeosets[0]);
  }
  void        InitPreferredGeosets();
  void        InitializeNPCItems();

 protected:
  HCHARGEOSET   m_geosetHandle;
  HTEXCOMPONENT m_texComponent;
  UINT          m_preferredGeosets[15];

 public:
  int                     GetDisplayHealth() const;
  void                    SignalDisplayHealthUpdate() const;
  void                    UpdateDisplayHealth();
  BOOL                    IsInStandSitTransition();
  BOOL                    IsInSitSleepPosition();
  virtual UNITAFFILIATION GetGUIDAffiliation(WOWGUID unit) const;
  virtual int             GetSpellRank(int spellID) const;
  int          GetSpellLevel(int spellID) const {
    return (UINT)GetSpellRank(spellID) / 5;
  }
  virtual bool  GetDefenseSkillRank(int &base, int &modifier) const { modifier = 0; base = 0; return false; }
  virtual bool  GetAttackSkillRank(int, int &base, int &modifier) const { modifier = 0; base = 0; return false; }
  virtual void  OnLevelChange();
  virtual float GetBlockChance() const { return 0.0f; }
  virtual float GetDodgeChance() const { return 0.0f; }
  virtual float GetParryChance() const { return 0.0f; }

 protected:
  int m_displayHealth;

 public:
  const SkillLineAbilityRec *LookupAbility(int spellID) const;
  bool                       IsSpellKnown(int spellID) const;
  bool                       IsSpellSuperceded(int spellID) const;
  int                        GetSpellSkillLine(int spellID) const;
  virtual int                GetSpellCastingTime(int spellID) const;
  void                       SetImpactKitEffect(int spellID, CGUnit_C *target, const SpellVisualKitRec *impactKit, int immediate);
  void                       PlayImpactKit(int spellID, const SpellVisualKitRec *impactKit);
  void                       CheckPendingImpactKit();
  void                       AddSpellProcAuraEffect(int auraslot, const SpellVisualKitRec *rec);
  void                       AddSpellProcOneShotEffect(int spellID, const SpellVisualKitRec *rec);
  void                       RemoveSpellProcAuraEffect(ACTIVEAURAINFO *rec);
  SPELLEFFECTDESC           *FindSpellEffectProcDesc(const SpellVisualKitRec *rec);
  void                       RefreshSpellProcEffects();
  void                       UpdateSpellProcEffects(float elapsedTime);
  void                       AddEmissiveColor(const NTempest::CImVector &color);
  void                       RemoveEmissiveColor(const NTempest::CImVector &color);
  void                       SetStandStateAnim(int standAnim);
  void                       SetWalkStateAnim(int walkAnim);
  int                        GetStandStateAnim(HMODEL model) const;
  int                        GetWalkStateAnim() const;
  const SpellVisualRec      *GetAppropriateSpellVisual(const SpellRec *spellRec, SpellVisualRec &filled) const;
  SPELLEFFECTDESC           *GetActiveEffect(LIST(SPELLEFFECTDESC) & list);
  void                       AddHitAnimHolds(int spellID, const TSStackArray<WOWGUID> &targets);
  void                       CheckPendingSpellAnimHits();
  void                       SpellAnimHit(int spellID);

 private:
  void InternalProcessSpellProcEffects(SPELLPROC_ACTION action, float elapsed);

  LISTDECL(IMPACTEFFECTDESC, m_impactEffectsDesc);
  LISTDECL(SPELLEFFECTDESC, m_spellEffectLists[11]);
  NTempest::C3iVector      m_currentEmissive;
  int                      m_pendingHitSpellID;
  TSGrowableArray<WOWGUID> m_pendingHitAnimVictims;
  int                      m_auraFlags[56];
  int                      m_walkStateAnim;
  int                      m_standStateAnim;
  float                    m_baseRadius;

 public:
  static int GetAnimPriority(int state);
  void       OnDynamicFlagsChanged(UINT oldValue);
  void       OnChannelSpellChanged(UINT oldSpell);
  void       ClearSavedChannelSpellTargets();
  int  GetSavedChannelSpellID() const {
    return m_savedChannelSpellID;
  }
  const TSGrowableArray<WOWGUID> &GetSavedChannelSpellTargets() const {
    return m_savedChannelSpellTargets;
  }
  bool IsBeingStalked() const {
    return (m_unit->dynamicFlags >> 1) & 1;
  }
  bool GetLootPermission() const;
  void DrawBowString(const NTempest::C3Vector &cameraPos);
  void ShowHandArrow(int show);
  void SetShowHandArrowFlag(int show);
  bool GetShowingHandArrow() const {
    return (m_flags >> 19) & 1;
  }
  void SetShowingHandArrowFlag(int showing);
  void      SetAmmoDisplay(UINT displayID, UINT inventoryType) {
    m_ammoDisplayID = displayID;
    m_ammoInvType = inventoryType;
  }
  HMODEL GetRangedWeaponModel();
  void   ClearRangedStandTimer();
  void   OnRangedStandTimer();
  void   SetRangedStandTimer();

 protected:
  UINT m_ammoDisplayID;
  UINT m_ammoInvType;
  UINT m_rangedStandTimer;

 public:
  virtual void UpdateObjComponentVisuals(const CGItem_C *, const ItemEnchantment *, int) {}
  virtual void ClearItemVisuals(ACTIVEATTACHMENTINFO *) {}
  virtual void SetItemVisuals(ACTIVEATTACHMENTINFO *, const ItemVisualsRec *, bool) {}

 protected:
  void AddObjectComponentBySlot(
      int  invSlot,
      int  displayID,
      int  inventoryType,
      bool forceAlternate,
      bool deferApply,
      bool sheathe,
      int  sheathedAttachmentPoint,
      bool showHidden
  );

  ACTIVEATTACHMENTINFO *CreateAttachmentInfo(
      int  invSlot,
      int  displayID,
      int  inventoryType,
      bool forceAlternate,
      bool sheathe,
      int  sheathedAttachmentPoint,
      bool showHidden
  );

  void RemoveObjectComponentByInvSlot(int invSlot, bool deferDeleteFromModel, bool removeRecord);
  bool SheatheObjComponent(int slot, bool sheathe);
  void ClearActiveAttachmentInfo();
  void SetAttachmentHidden(int attachmentSlot, bool hide);
  bool ApplyAttachmentInfo(HMODEL characterModel, bool sheathe, int attachmentSlot, bool force);
  bool UpdateVisibilitySlots(HMODEL characterModel, int attachmentSlot, ACTIVEATTACHMENTINFO **&found, int displayID, bool deferApply);
  bool WeaponAttached(COMBATHAND hand) const;
  void ClearWeaponTrailHandles();
  void ClearDeferredAttachment(HMODEL charModel, int slot);
  void RefreshAttachmentInfo(HMODEL model);

  ACTIVEATTACHMENTINFO *m_attachments[5];
  ACTIVEATTACHMENTINFO *m_deferredAttachments[5];
  INT_PTR               m_weaponTrails[5];

 public:
  void   ReinitializePaperdollModel();
  void   CreatePaperdollModel();
  HMODEL GetPaperDollModel(bool duplicateModel);
  void   DestroyPaperdollModel();

 protected:
  HMODEL m_paperDollModel;

 public:
  void         CheckDeferredSheathing();
  void         SetSheatheReason(SHEATHEREASONS reason, bool on, bool suppressSound);
  void         SheatheOrUnsheatheItems(SHEATHEREASONS reason, bool sheathe, bool playSound);
  void         MaybeStartSheatheAnim();
  void         DisableWeaponTrails();
  void         HandleSheatheAnimEvent(bool clearSheatheAnim, bool suppressSound);
  void         SheatheAnimEndHandler();
  bool         IsItemSwapFlagSet() const;
  void         SetItemSwapFlag(bool set);
  void         SetWeaponMode(WEAPONMODE mode);
  void         WeaponModeChanged();
  void         UpdateSheatheRangedReasons(bool suppressSound);
  virtual void SetLastWeaponModeSent(int mode) {}
  void         HandlePrecastStart(bool precast);
  void         HandlePrecastStop(int spellID, bool force);

 protected:
  bool SetSheathingSequence();
  void HandleRemotePlayerSheathing();
  void HandleLocalPlayerSheathing();
  bool SheatheAnimPlaying() const;
  bool SheatheAnimEventEncountered() const {
    return (m_animFlags >> 16) & 1;
  }
  void SetSheatheEventEncountered(bool encountered);

  int             m_sheatheReasons;
  ANIMENUMERATION m_handAnim[NUMHANDS];
  UINT            m_deferredSheatheFlags;
  SHEATHEREASONS  m_deferredSheatheReason;

 public:
  void    ClearTrackingTarget(bool snapToTargetOnClear);
  void    SaveTrackingTarget(WOWGUID target, TRACKTYPE type, bool snapToTargetOnClear);
  WOWGUID GetTrackingTarget() const;
  bool    TrackingTargetMoving() const;
  void    HandleFollowTarget();
  void    OnMovementInitiated(bool facingOnly);
  void    OnMoveStartLocal(DWORD eventTime, int forward);
  void    OnMoveStopLocal(DWORD eventTime);
  void    OnStrafeStartLocal(DWORD eventTime, int left);
  void    OnStrafeStopLocal(DWORD eventTime);
  void    OnTurnStartLocal(DWORD eventTime, int left);
  void    OnTurnStopLocal(DWORD eventTime);
  void    OnSetFacingLocal(DWORD eventTime, float facing);
  void    OnSetRawFacingLocal(DWORD eventTime, float facing);
  void    OnPitchStartLocal(DWORD eventTime, int up);
  void    OnPitchStopLocal(DWORD eventTime);
  void    OnSetPitchLocal(DWORD eventTime, float pitch);
  void    OnJumpLocal(DWORD eventTime);
  void    OnSwimStartLocal(DWORD eventTime);
  void    OnSwimStopLocal(DWORD eventTime);
  void    OnRunSpeedChangeLocal(DWORD eventTime, NETMESSAGE msgID, float speed);
  void    OnWalkSpeedChangeLocal(DWORD eventTime, float speed);
  void    OnSwimSpeedChangeLocal(DWORD eventTime, NETMESSAGE msgID, float speed);
  void    OnAllSpeedChangeLocal(DWORD eventTime, float speed);
  void    OnTurnRateChangeLocal(DWORD eventTime, float rate);
  void    OnSetRunModeLocal(DWORD eventTime, int run);
  void    ToggleRunModeLocal(DWORD eventTime);
  bool    IsShapeShifted() const;
  void    AttackUnit(CGUnit_C *newVictim);
  void    OnCombatModeTimer();

 protected:
  int                      m_savedChannelSpellID;
  TSGrowableArray<WOWGUID> m_savedChannelSpellTargets;
  SPELLEFFECTDESC         *m_channelSpellEffect;
  const SpellRec          *m_shapeShiftPoof;

 public:
  void ClearFishingObject();
  void ProcessChannelObject();

 protected:
  FishingLineObject *m_fishingLineObject;
};

void CGUnit_C_RenderBowStrings(const NTempest::C3Vector &c);

void ClearSpecialEffects(HMODEL model);
