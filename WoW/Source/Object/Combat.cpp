#include <Base/Base.h>
#include <Gx/Gx.h>
#include <WowConst.h>
#include <MapDefs.h>

#include "Object/UnitCombat.h"

#include "Object/Object.h"
#include <stdio.h>

void CCombat::SetAttacking(WOWGUID victim) {
  FATALASSERT(victim);
  m_victim = victim;
}

void CCombat::GetClientInitData(CClientObjCreate *init) const {
  init->victim = m_victim;
}

void CCombat::SetClientInitData(const CClientObjCreate &init) {
  m_victim = init.victim;
}

WOWGUID CCombat::IsAttacking() const {
  return m_victim;
}

void CCombatClient::SetAttackSent(WOWGUID victim) {
  m_victim = victim;
  m_attackSent = 1;
}
