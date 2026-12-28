#include "stdafx.h"
#include "Game.h"
#include "..\Feld.h"
#include "..\XMLParser\CDungeonMap.h"
#include "..\XMLParser\MonsterInfos.h"
#include "..\Mobs\Monster.h"
#include "..\Mobs\MobGroups\GrpHeld.h"
#include "..\Mobs\MobGroups\GrpMonster.h"
#include "..\SpecialTile\CDoor.h"
#include "..\SpecialTile\CPit.h"
#include "..\Items\MagicMissile.h"
#include "..\Items\Item.h"
#include "..\CalculationHelper\CHelpfulValues.h"

void CGame::MoveMonsters(VEKTOR monsterPos, GameEvents& events) {
	CField* field = GetMap()->GetField(monsterPos);
	CGrpMonster* pGrpMon = field->GetMonsterGroup();
	if (pGrpMon)
	{
		pGrpMon->Altern(field);
		if (!pGrpMon->isAlive()) {
			// Gruppe ausgestorben!
			std::deque<CItem*> inventory = pGrpMon->DropInventory();
			if (!inventory.empty()) {
				for (CItem* pItem : inventory) {
					field->PutItem(pItem, pGrpMon->GetLastPos());
				}
				inventory.clear();
			}
			field->RemoveMonsterGroup();
		}
		else {
			CMonsterConst mc = GetMonsterInfos()->GetMonsterInfo(pGrpMon->GetType());

			CPit* pit = field->HolePit();
			if (pit && pit->GetState() == CPit::Opened && !mc.levitate) {
				monsterPos = MoveDown(monsterPos);
				pGrpMon->FallingDamage();
			}
			if (pGrpMon->AnyoneReadyToMove())
			{
				VEKTOR target = MonsterMoveOrAttack(pGrpMon, events);
				if (target.x != monsterPos.x || target.y != monsterPos.y) {
					CField* targetField = GetMap()->GetField(target);
					field->SetMonsterGroup(NULL);
					targetField->SetMonsterGroup(pGrpMon);
					pGrpMon->SetVector(target);
					pGrpMon->AttackOrMoveDone();
				}
			}
		}

	}
}

void CGame::MoveDoors(VEKTOR position, GameEvents& events) {
	CField* field = GetMap()->GetField(position);
	CGrpHeld* pGrpHeroes = GetMap()->GetHeroes();
	CGrpMonster* pGrpMonsters = field->GetMonsterGroup();
	int heightOfSomeoneBelowDoor = 0;
	if (pGrpMonsters)
	{
		CMonsterConst mc = GetMonsterInfos()->GetMonsterInfo(pGrpMonsters->GetType());
		heightOfSomeoneBelowDoor = mc.height;
	}
	if (CHelpfulValues::VectorEqual(pGrpHeroes->GetVector(), position)) {
		heightOfSomeoneBelowDoor = 3;
	}
	CDoor* pDoor = field->HoleDoor();
	if (pDoor) {
		if ((pDoor->getState() == CDoor::DoorState::OPENING) ||
			(pDoor->getState() == CDoor::DoorState::CLOSING))
		{
			if (pDoor->ContinueMoving(heightOfSomeoneBelowDoor)) {
				AddSound(events, Sound::HitWall, position);
				if (pGrpMonsters) {
					pGrpMonsters->FallingDamage();
					pGrpMonsters->Scare();
				}
				else if (heightOfSomeoneBelowDoor > 0) {
					pGrpHeroes->FallingDamage();
				}
			}
			else {
				AddSound(events, Sound::Door, position);
			}
		}
	}
}

VEKTOR CGame::MonsterMoveOrAttack(CGrpMonster* pGrpMon, GameEvents& events) {
	// todo nur Einzelmonster?
	// 
	// 
	// Prüfen: Held angreifbar? 
	CGrpHeld* pGrpHeroes = GetMap()->GetHeroes();
	VEKTOR heroPos = pGrpHeroes->GetVector();
	VEKTOR monPos = pGrpMon->GetVector();
	VEKTOR targetPos;
	CMonsterConst mc = GetMonsterInfos()->GetMonsterInfo(pGrpMon->GetType());
	boolean collision = false;
	int xDist = monPos.x - heroPos.x;
	int yDist = monPos.y - heroPos.y;
	int absDist = abs(xDist) + abs(yDist);

	if (monPos.z != heroPos.z) return monPos; // Falsche Etage, nix tun!
	if (pGrpMon->IsScared()) {
		if (pGrpMon->AnyoneReadyToMove())
		{
			targetPos = CHelpfulValues::GetNextFieldKoord(RUECKWAERTS, pGrpMon->GetDirection(), 1, monPos);
			// klappt nicht bei side-attack!
			if (!collision) {
				pGrpMon->ReduceScaredCounter();
				targetPos = GrpMonsterWalkTo(monPos, targetPos, collision, mc.levitate);
			}
			else {
				DIRECTION newDirection;
				if (rand() % 2 == 0) {
					newDirection = LINKS_STRAFE;
				}
				else {
					newDirection = RECHTS_STRAFE;
				}
				targetPos = CHelpfulValues::GetNextFieldKoord(newDirection, pGrpMon->GetDirection(), 1, monPos);

				pGrpMon->DrehenAbsolut((COMPASS_DIRECTION)newDirection);
			}
			return targetPos;
		}
	}
	else {
		if (absDist > MONSTER_SIGHT) return monPos; // Gruppe noch nicht bemerkt

		int monIndex = pGrpMon->MonsterIndexReadyToAttack();
		if (monIndex >= 0) {
			COMPASS_DIRECTION direction = pGrpMon->GetMonster(monIndex)->GetDirection();
			int power = mc.attack_power;
			for (int range = mc.spell_casting_range; range >= 1; range--) {
				// Versuch, in Blickrichtung anzugreifen!
				if (!mc.side_attack)
				{
					if (TryToAttack(pGrpMon, monIndex, direction, range, power, absDist, events))
					{
						return monPos;
					}
				}
				else {
					for (int dir = 1; dir < 5; dir++)
					{
						if (TryToAttack(pGrpMon, monIndex, (COMPASS_DIRECTION)dir, range, power, absDist, events)) {
							pGrpMon->TurnToHero(heroPos); // automatisch anschauen, sonst klappt fliehen später nicht
							return monPos;
						}
					}
				}
			}
		}
		targetPos = CHelpfulValues::GetNextFieldKoord(VORWAERTS, pGrpMon->GetDirection(), 1, pGrpMon->GetVector());
		CField* targetField = GetMap()->GetField(targetPos);
		if (pGrpMon->AnyoneReadyToMove())
		{
			if (absDist == 1) {
				// Steht neben Held, falsch gedreht -> drehen!
				pGrpMon->TurnToHero(heroPos);
				pGrpMon->TryToAdvanceToFirstRow(heroPos);
				return monPos;
			}
			// Nein: Bewege näher / drehe hin
			// todo: schlauer bewegungsalgorithmus!

			int targetDist = (abs(targetPos.x - heroPos.x) + abs(targetPos.y - heroPos.y));
			if ((targetPos.x != monPos.x || targetPos.y != monPos.y) && !targetField->BlockedToWalk()) {

				if (absDist > targetDist)
				{
					// Kommt näher => Move!
					targetPos = GrpMonsterWalkTo(monPos, targetPos, collision, mc.levitate);
					if (!collision)
					{
						switch (pGrpMon->GetType()) {
						case SKELETON:
							AddSound(events, Sound::MoveSkeleton, pGrpMon->GetVector()); break;
						case GIANT_SCORPION:
						case SCREAMER:
						case ROCKPILE:
						case MAGENTA_WORM:
						case PAINRAT:
						case RUSTER:
						case OITU:
							AddSound(events, Sound::MoveScreamer, pGrpMon->GetVector()); break;
						case MUMMY:
						case GIGGLER:
						case TROLIN:
						case VEXIRK:
						case DEMON:
						case STONE_GOLEN:
							AddSound(events, Sound::MoveMummy, pGrpMon->GetVector()); break;
						case GHOST:
							break;
						case WATER_ELEMENTAL:
						case SWAMP_SLIME:
							AddSound(events, Sound::MoveSwampSlime, pGrpMon->GetVector()); break;
						case COUATL:
						case GIANT_WASP:
							AddSound(events, Sound::MoveGiantWasp, pGrpMon->GetVector()); break;
						case RED_DRAGON:
							AddSound(events, Sound::MoveRedDragon, pGrpMon->GetVector()); break;
						}
						return targetPos;
					}
				}
				else {
					if (absDist < targetDist)
						pGrpMon->TurnToHero(heroPos);
					// neues Ziel weiter weg -> drehen!
				}
			}
			else {
				if (absDist < targetDist)
					pGrpMon->TurnToHero(heroPos);
				// neues Ziel weiter weg -> drehen!

			}
			// TODO stairs
			if (abs(xDist) >= abs(yDist)) {
				if (xDist > 0) {
					// Monster steht tendenziel rechts vom mir -> versuch nach links zu gehen (+drehen)
					// TODO
				}
			}
		}

	}
	return monPos;

}

boolean CGame::TryToAttack(CGrpMonster* pGrpMon, int index, COMPASS_DIRECTION direction, int range, int power, int absDist, GameEvents& events) {
	CMonster* attackingMonster = pGrpMon->GetMonster(index);
	VEKTOR monPos = pGrpMon->GetVector();
	VEKTOR targetPos = CHelpfulValues::GetNextFieldKoord(VORWAERTS, direction, range, monPos);
	CGrpHeld* pGrpHeroes = GetMap()->GetHeroes();
	VEKTOR heroPos = pGrpHeroes->GetVector();
	CField* monsterField = GetMap()->GetField(monPos); // get field where monster actual is

	if (targetPos.x == heroPos.x && targetPos.y == heroPos.y) {
		bool anyObstacle = false;
		if (range > 1) {
			for (int checkRange = range - 1; checkRange >= 1; checkRange--) {
				VEKTOR checkPos = CHelpfulValues::GetNextFieldKoord(VORWAERTS, direction, checkRange, pGrpMon->GetVector());
				CField* checkField = GetMap()->GetField(checkPos);
				if (checkField->BlockedToWalk()) {
					anyObstacle = true;
					break;
				}
			}
		}
		if (!anyObstacle)
		{
			pGrpMon->AttackHero(index, monPos, heroPos);

			switch (pGrpMon->GetType()) {
			case SKELETON:
			case ANIMATED_ARMOUR:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackSkeleton, pGrpMon->GetVector());
				break;
			case SCREAMER:
			case OITU:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackScreamer, pGrpMon->GetVector()); break;
				break;
			case ROCKPILE:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackRockpile, pGrpMon->GetVector()); break;
				break;
			case MAGENTA_WORM:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackMagentaWorm, pGrpMon->GetVector()); break;
				break;
			case MUMMY:
			case GHOST:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackMummy, pGrpMon->GetVector()); break;
				break;
			case GIGGLER:
				AddSound(events, Sound::AttackGiggler, pGrpMon->GetVector()); break;
				// todo stealing !
				break;
			case TROLIN:
			case STONE_GOLEN:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackTrolin, pGrpMon->GetVector()); break;
				break;
			case PAINRAT:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackPainRat, pGrpMon->GetVector()); break;
				break;
			case WATER_ELEMENTAL:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackWaterElemental, pGrpMon->GetVector()); break;
				break;
			case RUSTER:
			case BLACK_FLAME:
				// silent attack
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false); break;
				break;
			case GIANT_SCORPION:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				AddSound(events, Sound::AttackGiantScorpion, pGrpMon->GetVector()); break;
				break;
			case GIANT_WASP:
				pGrpHeroes->DamageFrom(attackingMonster, monPos, false);
				// m_pDoc->PlayDMSound("C:\\Users\\micha\\source\\repos\\DungeonMaster\\sound\\DMCSB-SoundEffect-Attack(GiantScorpion)"); break;
				break;
			case SWAMP_SLIME:
			case WIZARDS_EYE:
			case VEXIRK:
			case MATERIALIZER:
			case DEMON:
			case RED_DRAGON:
				CMagicMissile::MagicMissileType type = CMagicMissile::Dust;
				switch (pGrpMon->GetType())
				{
				case VEXIRK: type = static_cast<CMagicMissile::MagicMissileType>(rand() % 4); break;
				case MATERIALIZER: type = static_cast<CMagicMissile::MagicMissileType>(2 + rand() % 2); break;
				case WIZARDS_EYE: type = CMagicMissile::Lightning; break;
				case SWAMP_SLIME: type = CMagicMissile::PoisonBlob; break;
				case DEMON: type = CMagicMissile::Fireball; break;
				case RED_DRAGON:
					AddSound(events, Sound::AttackPainRat, pGrpMon->GetVector());
					type = CMagicMissile::Fireball;
					break;
				}
				CMagicMissile* missile = new CMagicMissile(type, power, monPos);
				VEKTOR force = CHelpfulValues::MakeVektor(direction, power * 4);
				missile->m_flyForce = force;
				if (attackingMonster->IsLeftForPlayer(monPos, heroPos))
				{
					monsterField->CastMissile(missile, CHelpfulValues::GetFirstPositionFromDirection(direction));
				}
				else {
					monsterField->CastMissile(missile, CHelpfulValues::GetSecondPositionFromDirection(direction));
				}

				// todo monster infos https://gamefaqs.gamespot.com/snes/588299-dungeon-master/faqs/33244
				break;
			}
			attackingMonster->AttackOrMoveDone();
			return true;
		}
	}
	return false;
}

VEKTOR CGame::GrpMonsterWalkTo(VEKTOR fromPos, VEKTOR toPos, boolean& collision, bool levitate) {
	CField* pField = GetMap()->GetField(toPos);
	FeldTyp iTyp = pField->HoleTyp();
	CGrpHeld* pGrpHelden = GetMap()->GetHeroes();
	CGrpMonster* otherGroup = pField->GetMonsterGroup();

	if (pField->BlockedToWalk() || otherGroup) {
		collision = true;
		return fromPos;
	}
	CPit* pit = pField->HolePit();
	if (pit && !levitate) {
		collision = true;
		return fromPos;
	}
	if (CHelpfulValues::VectorEqual(pGrpHelden->GetVector(), toPos)) return fromPos;
	if (iTyp == FeldTyp::EMPTY || iTyp == FeldTyp::PIT || iTyp == FeldTyp::TELEPORT) {
		collision = false;
	}
	else if (iTyp == FeldTyp::STAIRS) {
		// monsters do not use stairs!
		collision = true;
		return fromPos;
	}
	return toPos;
}
