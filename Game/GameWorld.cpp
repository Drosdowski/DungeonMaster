#include "stdafx.h"
#include "Game.h"
#include "..\Feld.h"
#include "..\XMLParser\CDungeonMap.h"
#include "..\Mobs\Monster.h"
#include "..\Mobs\MobGroups\GrpHeld.h"
#include "..\Mobs\MobGroups\GrpMonster.h"
#include "..\Mobs\Held.h"
#include "..\Items\MagicMissile.h"
#include "..\SpecialTile\CDoor.h"
#include "..\CalculationHelper\CHelpfulValues.h"

void CGame::MoveAnythingNearby(GameEvents& events)
{
	VEKTOR hero = GetHeroes()->GetVector();
	FallingHeroes(hero, events);
	CDungeonMap* map = GetMap();

	std::vector<VEKTOR> area;
	for (int i = max(hero.x - 4, 0); i < min(hero.x + 4, map->GetMaxWidth(hero.z)); i++) {
		for (int j = max(hero.y - 4, 0); j < min(hero.y + 4, map->GetMaxHeight(hero.z)); j++) {
			area.push_back(VEKTOR{ i, j, hero.z });
		}
	}

	for (VEKTOR pos : area) {
		TeleportAll(pos, events);
	}

	// Erst die Gruppen einsammeln, damit jede nur einmal pro Tick an die Reihe kommt
	std::vector<std::pair<VEKTOR, CGrpMonster*>> groups;
	for (VEKTOR pos : area) {
		CGrpMonster* group = map->GetField(pos)->GetMonsterGroup();
		if (group) {
			groups.push_back({ pos, group });
		}
	}
	for (const auto& entry : groups) {
		if (map->GetField(entry.first)->GetMonsterGroup() == entry.second) {
			MoveMonsters(entry.first, events);
		}
	}

	for (VEKTOR pos : area) {
		MoveDoors(pos, events);
		PrepareMoveObjects(pos);
		CheckFlyingItemCollisions(pos);
	}

	MoveMissiles(area, events);

	// nach den Geschossen: eine Bombe darf nicht sofort verschwinden
	for (VEKTOR pos : area) {
		MoveItems(pos, events);
	}
}

// Erst alle Geschosse einsammeln, dann jedes genau einmal bewegen. Sonst wird ein
// Geschoss, das in ein noch nicht besuchtes Feld fliegt, erneut bewegt.
void CGame::MoveMissiles(const std::vector<VEKTOR>& area, GameEvents& events)
{
	struct Entry
	{
		VEKTOR position;
		SUBPOS_ABSOLUTE subPos;
		CMagicMissile* missile;
	};
	std::vector<Entry> missiles;
	for (VEKTOR pos : area) {
		CField* field = GetMap()->GetField(pos);
		for (int s = 0; s < 4; s++) {
			SUBPOS_ABSOLUTE subPos = (SUBPOS_ABSOLUTE)s;
			for (CMagicMissile* missile : field->GetMagicMissile(subPos)) {
				missiles.push_back({ pos, subPos, missile });
			}
		}
	}

	for (const Entry& entry : missiles) {
		MoveMissile(entry.position, entry.subPos, entry.missile, events);
	}
}

bool CGame::MoveMissile(VEKTOR position, SUBPOS_ABSOLUTE posAbs, CMagicMissile* topMissile, GameEvents& events)
{
	CField* field = GetMap()->GetField(position);
	CGrpHeld* pGrpHeld = GetMap()->GetHeroes();
	CGrpMonster* pGroupMonster = field->GetMonsterGroup();
	VEKTOR posHero = pGrpHeld->GetVector();
	CHeld* pHero = pGrpHeld->GetHeroBySubPos(posAbs);
	boolean hitsPlayer = (pHero != NULL) && CHelpfulValues::VectorEqual(position, posHero) && (!CHelpfulValues::VectorEqual(topMissile->GetOrigin(), posHero));
	CMonster* pHittedMonster = pGroupMonster ? pGroupMonster->GetMonsterByAbsSubPos(posAbs) : NULL;
	COMPASS_DIRECTION topMissileDir = topMissile->GetDirection();
	CField* newField = field;
	CDoor* pDoor = NULL;
	VEKTOR impact = position; // Ort der Explosion
	CGrpMonster* pImpactGroup = pGroupMonster;
	// if (!topMissile->HasMovedThisTick()) {

	SUBPOS_ABSOLUTE newPos = CHelpfulValues::FindNextSubposWithoutFieldChange(posAbs, topMissile->m_flyForce);
	if (topMissile->IsExploding() && newPos == posAbs) {
		// schon explodiert - Gift & Staubwolke
		if (topMissile->GetType() == CMagicMissile::MagicMissileType::Poison || topMissile->GetType() == CMagicMissile::MagicMissileType::Dust) {
			// Gift- und Staubwolke verschwinden langsam
			if (topMissile->GetStrength() > 1) {
				topMissile->DecreaseStrength();
				return true;
			}
			else {
				field->TakeMissile(posAbs, topMissile); // out of energy, gone
				delete topMissile;
				return false;
			}
		}
		else {
			if ((hitsPlayer || pHittedMonster) &&
				(topMissile->GetType() == CMagicMissile::MagicMissileType::PoisonBlob ||
					topMissile->GetType() == CMagicMissile::MagicMissileType::Fireball ||
					topMissile->GetType() == CMagicMissile::MagicMissileType::Lightning))
			{
				if (topMissile->GetType() == CMagicMissile::MagicMissileType::PoisonBlob)
				{
					AddSound(events, Sound::ExplodingSpell, position);
					if (hitsPlayer)
					{
						pHero->AddDmg(topMissile->GetStrength() * 6);
						pHero->AddPoison(topMissile->GetStrength());
					}
					else {
						pHittedMonster->AddDmg(topMissile->GetStrength() * 6);
						pHittedMonster->AddPoison(topMissile->GetStrength());
					}
				}
				else {
					AddSound(events, Sound::ExplodingFireball, position);
					if (hitsPlayer)
					{
						pGrpHeld->DoDamage(topMissile->GetStrength() * 10, 0, position, true);
					}
					else {
						pGroupMonster->DoDamage(topMissile->GetStrength() * (rand() % 6 + 1), 0, position, true);
					}
				}
			}
			delete field->TakeMissile(posAbs, topMissile);
			return true;
		}
	}
	else if (newPos == OUTSIDE) {
		// Feld verlassen
		newField = GetMap()->GetField(position.x + sign(topMissile->m_flyForce.x), position.y + sign(topMissile->m_flyForce.y), position.z);

		if (!newField->BlockedToWalk() && !hitsPlayer && !pHittedMonster) {
			// weiterfliegen, keine Kollision
			field->TakeMissile(posAbs, topMissile);
			newField = ChangeFieldWithTeleporter(newField, posAbs, topMissileDir);
			topMissile->SetDirection(topMissileDir);
			newField = ChangeFieldWithStairs(newField, topMissile, posAbs);
			// westlich von west ist ost => anders rum subpos suchen
			newPos = CHelpfulValues::FindNextSubposWithoutFieldChange(posAbs, VEKTOR{ -topMissile->m_flyForce.x, -topMissile->m_flyForce.y, 0 });

			newField->CastMissile(topMissile, newPos);
			topMissile->SetDone();
			return true;
		}
		// Geschlossene Tür: erst ins Türfeld fliegen und dort explodieren (bei Wand sofort davor).
		if (!hitsPlayer && !pHittedMonster && newField->BlockedToWalk()) {
			pDoor = newField->HoleDoor();
			if (pDoor) {
				field->TakeMissile(posAbs, topMissile);
				topMissile->SetDirection(topMissileDir);
				newPos = CHelpfulValues::FindNextSubposWithoutFieldChange(posAbs, VEKTOR{ -topMissile->m_flyForce.x, -topMissile->m_flyForce.y, 0 });
				newField->CastMissile(topMissile, newPos);
				impact = VEKTOR{ position.x + sign(topMissile->m_flyForce.x), position.y + sign(topMissile->m_flyForce.y), position.z };
				pImpactGroup = newField->GetMonsterGroup();
			}
		}
	}

	if (pHittedMonster || hitsPlayer || newField->BlockedToWalk()) {
		// Missile hits something!

		topMissile->Explode();
		if (topMissile->GetType() == CMagicMissile::Fireball || topMissile->GetType() == CMagicMissile::Lightning)
		{
			AddSound(events, Sound::ExplodingFireball, impact);
			if (CHelpfulValues::VectorEqual(impact, posHero)) {
				pGrpHeld->DoDamage(topMissile->GetStrength() * 10, 0, impact, true);
			}
			else if (pImpactGroup) {
				pImpactGroup->DoDamage(topMissile->GetStrength() * (rand() % 6 + 1), 0, impact, true);
			}
		}
		else if (topMissile->GetType() == CMagicMissile::Poison || topMissile->GetType() == CMagicMissile::PoisonBlob || topMissile->GetType() == CMagicMissile::AntiMagic || topMissile->GetType() == CMagicMissile::OpenDoor) {
			AddSound(events, Sound::ExplodingSpell, impact);
		}
		topMissile->SetDone();
		if (pDoor) {
			if ((topMissile->GetType() == CMagicMissile::Fireball || topMissile->GetType() == CMagicMissile::Lightning) && pDoor->destroyedByFireball()) {
				pDoor->SetState(CDoor::DESTROYED);
			}
			if (topMissile->GetType() == CMagicMissile::OpenDoor && pDoor->hasButton() && pDoor->getState() == CDoor::CLOSED)
			{
				pDoor->Toggle();
			}
		}
	}
	else {
		field->TakeMissile(posAbs, topMissile);
		if (topMissile->IsFlying()) {
			topMissile->ReduceSpeed();
			field->CastMissile(topMissile, newPos);
			return true;
		}
		else {
			delete topMissile;
			return false;
		}
	}
	//}
	return true;
}
