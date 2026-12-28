#include "stdafx.h"
#include "Game.h"
#include "..\Feld.h"
#include "..\XMLParser\CDungeonMap.h"
#include "..\XMLParser\ItemInfos.h"
#include "..\XMLParser\AttackInfos.h"
#include "..\XMLParser\MonsterInfos.h"
#include "..\Mobs\Monster.h"
#include "..\Mobs\Held.h"
#include "..\Mobs\MobGroups\GrpHeld.h"
#include "..\Mobs\MobGroups\GrpMonster.h"
#include "..\SpecialTile\CDoor.h"
#include "..\SpecialTile\CPit.h"
#include "..\SpecialTile\CStairs.h"
#include "..\SpecialTile\CTeleporter.h"
#include "..\SpecialTile\TrickWall.h"
#include "..\Items\Item.h"
#include "..\Items\Weapon.h"
#include "..\Items\Container.h"
#include "..\Items\Potion.h"
#include "..\Items\CActuator.h"
#include "..\Items\MagicMissile.h"
#include "..\CalculationHelper\CHelpfulValues.h"
#include <cassert>

void CGame::FallingHeroes(VEKTOR heroPos, GameEvents& events) {
	CField* pField = m_pMap->GetField(heroPos);
	CPit* pit = pField->HolePit();
	if (pit)
	{
		if (pit->GetState() == CPit::Opened) {
			heroPos = MoveDown(heroPos);
			CGrpHeld* pGrpHelden = m_pMap->GetHeroes();
			pGrpHelden->Laufen(heroPos, true);
			pGrpHelden->FallingDamage();
			AddSound(events, Sound::FallingAndDying, GetHeroes()->GetVector());
		}
	}
}

VEKTOR CGame::GrpHeroWalkTo(VEKTOR toPos, boolean& collision)
{
	CField* pField = m_pMap->GetField(toPos);
	FeldTyp iTyp = pField->HoleTyp();
	CGrpHeld* pGrpHelden = m_pMap->GetHeroes();
	CGrpMonster* pGrpMonster = pField->GetMonsterGroup();
	VEKTOR fromPos = pGrpHelden->GetVector();

	if (pField->BlockedToWalk()) {
		collision = true;
		return fromPos;
	}
	if (pGrpMonster) return fromPos;
	if (iTyp == FeldTyp::EMPTY) {
		collision = false;
	}
	else if (iTyp == FeldTyp::PIT) {
		collision = false;
	}
	else if (iTyp == FeldTyp::TELEPORT) {
		collision = false;
	}
	else if (iTyp == FeldTyp::STAIRS) {
		collision = false;
		CStairs* stairsBegin = pField->HoleStairs();
		if (stairsBegin->GetType() == CStairs::StairType::DOWN)
		{
			toPos = MoveDown(toPos);
		}
		else {
			toPos = MoveUp(toPos);
		}
		// neue Richtung: Blick auf das einzige EMPTY Feld neben Hero

		CStairs* stairsEnd = m_pMap->GetField(toPos)->HoleStairs();

		pGrpHelden->DrehenAbsolut(stairsEnd->StairExit());
		pGrpHelden->ChangeCompass();
	}
	return toPos;
}

VEKTOR CGame::MoveDown(VEKTOR fromPos) {
	VEKTOR toPos = fromPos;
	toPos.z++;
	toPos.x += (m_pMap->GetOffset(fromPos.z).x - m_pMap->GetOffset(toPos.z).x);
	toPos.y += (m_pMap->GetOffset(fromPos.z).y - m_pMap->GetOffset(toPos.z).y);
	return toPos;
}

VEKTOR CGame::MoveUp(VEKTOR fromPos) {
	VEKTOR toPos = fromPos;
	toPos.z--;
	toPos.x += (m_pMap->GetOffset(fromPos.z).x - m_pMap->GetOffset(toPos.z).x);
	toPos.y += (m_pMap->GetOffset(fromPos.z).y - m_pMap->GetOffset(toPos.z).y);
	return toPos;
}

bool CGame::OnStairs() {
	return m_pMap->GetField(m_pMap->GetHeroes()->GetVector())->HoleTyp() == FeldTyp::STAIRS;
}

GameEvents CGame::DoActionForChosenHero(CGrpHeld* pGrpHero, int ActionId) {
	GameEvents events;
	VEKTOR monPos = CHelpfulValues::GetNextFieldKoord(VORWAERTS, pGrpHero->GetDirection(), 1, pGrpHero->GetVector());
	CHeld* pHero = (CHeld*)pGrpHero->GetHeroForAction();
	CGrpMonster* pVictims = GetMap()->GetField(monPos)->GetMonsterGroup();
	CAttackInfos* attackInfos = GetAttackInfos();
	CField* field = GetMap()->GetField(monPos);
	int diff = GetMap()->GetLevelDifficulty(monPos.z);
	if (pHero) {
		if (pHero->isAlive()) {
			CItem* item = pHero->GetItemCarrying(1);
			VEKTOR myPos = pGrpHero->GetVector();
			CWeapon* weapon = NULL;
			CString attackType;
			if (item && item->getItemType() == CItem::ItemType::WeaponItem) {
				weapon = (CWeapon*)item;
				attackType = weapon->GetAttributes().style[ActionId - 1].type;
			}
			else if (item && item->GetName() == "Rope") {
				attackType = "climb";
			}
			else {
				/*CWeaponAttributes att;
				att.fixAttributes.damage = 1;
				weapon = new CWeapon(HANDINDEX, att);*/
				attackType = "N"; // Punch / Kick / Warcry
			}
			if (attackType == "")
			{
				return events;
			}

			CAttackConst ac = attackInfos->GetAttack(attackType);

			if (attackType == "throw")
			{
				SUBPOS_ABSOLUTE abspos = pHero->HoleSubPosition();
				SUBPOS pos = CHelpfulValues::GetRelativeSubPosPassive(abspos, pGrpHero->GetDirection());

				if (!field->BlockedToWalk()) {
					CItem* item = pHero->GetItemCarrying(1);
					if (item) {
						COMPASS_DIRECTION grpDir = pGrpHero->GetDirection();
						SUBPOS_ABSOLUTE itemRegionReal = CHelpfulValues::GetRelativeSubPosActive(pos, grpDir);
						VEKTOR force = CHelpfulValues::MakeVektor(grpDir, 6);
						pHero->RemoveItemCarrying(1);
						field->ThrowItem(item, itemRegionReal, force);
						pGrpHero->EmptyHand();
						AddSound(events, Sound::AttackSkeleton, GetHeroes()->GetVector());
						pHero->ReduceStamina(ac.stamina);
						pGrpHero->setPhaseDelay(ac.fatigue);
						pGrpHero->setPhase(CHOOSE_HERO);
					}
				}

			}
			// Aktionen, die Monster nur erschrecken (bloße Hand: Aktion 3 = Warcry)
			else if (attackType == "blowhorn" || attackType == "warcry" || attackType == "calm"
				|| attackType == "brandish" || attackType == "confuse"
				|| (attackType == "N" && ActionId == 3)) {
				if (attackType == "blowhorn")
				{
					AddSound(events, Sound::BlowHorn, GetHeroes()->GetVector());
				}
				else if (attackType == "warcry" || attackType == "N") {
					// Warcry
					AddSound(events, Sound::WarCry, GetHeroes()->GetVector());
				}
				if (pVictims) {
					pVictims->Scare();
				}
				pHero->ReduceStamina(ac.stamina);
				pGrpHero->setPhaseDelay(ac.fatigue);
				pGrpHero->setPhase(CHOOSE_HERO);
			}
			else if (attackType == "climb") {
				CPit* pit = field->HolePit();
				if (pit) {
					pGrpHero->Laufen(monPos, false);
					pHero->ReduceStamina(ac.stamina);
					pGrpHero->setPhaseDelay(ac.fatigue);
				}
				pGrpHero->setPhase(CHOOSE_HERO);
			}
			else {
				// Nahkampf!
				if (pVictims) {
					CMonsterConst mc = m_pMonsterInfos->GetMonsterInfo(pVictims->GetType());
					int dmg = pHero->CalcDmg(weapon, ac, mc, diff);
					if (dmg > 0 && pHero->St().Aktuell > 10 * ac.stamina) {
						pVictims->DoDamage(dmg, 0, myPos, false); // true = Schaden an alle
						pHero->AttackModeWithDmg(dmg, 0);
						pHero->ReduceStamina(ac.stamina);
						pGrpHero->setPhaseDelay(max(3, ac.fatigue)); 
						pGrpHero->setPhase(SHOW_DAMAGE);
					}
					else {
						pHero->ReduceStamina(2);
						pGrpHero->setPhaseDelay(2);
						pGrpHero->setPhase(CHOOSE_HERO);
					}
				}
				AddSound(events, Sound::AttackSkeleton, GetHeroes()->GetVector());

				CDoor* pDoor = field->HoleDoor();
				if (pDoor && pDoor->getState() == CDoor::CLOSED)
				{
					AddSound(events, Sound::AttackTrolin, GetHeroes()->GetVector());
					if (pDoor->destroyedByForce())
					{
						pDoor->SetState(CDoor::DESTROYED);
					}
				}
				// kein Gegner: nichts anzuzeigen (sonst Anzeige des Treffers stehen lassen)
				if (!pVictims) {
					pGrpHero->setPhase(CHOOSE_HERO);
				}
			}
			pHero->setDelay(max(2, ac.fatigue));
		}
	}
	return events;
}
