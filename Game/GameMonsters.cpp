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
				VEKTOR below = MoveDown(monsterPos);
				CField* lower = GetMap()->GetField(below);
				if (!lower->GetMonsterGroup() &&
					!CHelpfulValues::VectorEqual(GetMap()->GetHeroes()->GetVector(), below)) {
					field->SetMonsterGroup(NULL);
					lower->SetMonsterGroup(pGrpMon);
					pGrpMon->SetVector(below);
					pGrpMon->ForgetTarget();
					pGrpMon->FallingDamage();
				}
				return;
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
			pGrpMon->ReduceScaredCounter();
			// erst rückwärts, dann seitlich, dann vorwärts: Hauptsache weiter weg von der Gruppe
			const DIRECTION escape[] = { RUECKWAERTS, LINKS_STRAFE, RECHTS_STRAFE, VORWAERTS };
			for (DIRECTION dir : escape) {
				if (mc.move_dur == IMMOBILE) break;
				targetPos = CHelpfulValues::GetNextFieldKoord(dir, pGrpMon->GetDirection(), 1, monPos);
				if (abs(targetPos.x - heroPos.x) + abs(targetPos.y - heroPos.y) <= absDist) continue;
				targetPos = GrpMonsterWalkTo(monPos, targetPos, collision, mc.levitate);
				if (!collision && !CHelpfulValues::VectorEqual(targetPos, monPos)) {
					AddMoveSound(events, pGrpMon);
					return targetPos;
				}
			}
			// in die Enge getrieben: stehen bleiben und die Gruppe ansehen
			pGrpMon->TurnToHero(heroPos);
			pGrpMon->AttackOrMoveDone();
		}
	}
	else {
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
		if (pGrpMon->AnyoneReadyToMove())
		{
			if (absDist == 1) {
				// Steht neben Held, falsch gedreht -> drehen!
				pGrpMon->RememberTarget(heroPos);
				pGrpMon->TurnToHero(heroPos);
				pGrpMon->TryToAdvanceToFirstRow(heroPos);
				return monPos;
			}

			VEKTOR step;
			if (!ChooseMonsterStep(pGrpMon, mc, step)) return monPos;

			// Erst in Laufrichtung drehen, dann gehen
			COMPASS_DIRECTION wanted = step.x > monPos.x ? EAST : step.x < monPos.x ? WEST
				: step.y > monPos.y ? SOUTH : NORTH;
			for (int i = 1; i < 5; i++) {
				CMonster* pMonster = pGrpMon->GetMonster(i);
				if (pMonster && pMonster->GetDirection() != wanted) {
					pGrpMon->TurnToHero(step); // dreht zum Nachbarfeld
					return monPos;
				}
			}

			targetPos = GrpMonsterWalkTo(monPos, step, collision, mc.levitate);
			if (!collision && !CHelpfulValues::VectorEqual(targetPos, monPos)) {
				AddMoveSound(events, pGrpMon);
				return targetPos;
			}
		}
	}
	return monPos;
}

bool CGame::CanMonsterEnter(CField* field, bool levitate) {
	if (field->BlockedToWalk()) return false; // Wand, nicht offene Tür, Trickwand
	if (field->HoleTyp() == FeldTyp::STAIRS) return false; // Monster nutzen keine Treppen
	CPit* pit = field->HolePit();
	return !pit || pit->GetState() != CPit::Opened || levitate;
}

// Gerade Linie (Bresenham); Wände, Türen und Trickwände verdecken die Sicht
bool CGame::HasLineOfSight(VEKTOR from, VEKTOR to) {
	int dx = abs(to.x - from.x), dy = abs(to.y - from.y);
	int sx = to.x > from.x ? 1 : -1, sy = to.y > from.y ? 1 : -1;
	int err = dx - dy;
	VEKTOR pos = from;
	while (pos.x != to.x || pos.y != to.y) {
		int e2 = 2 * err;
		bool stepX = e2 > -dy, stepY = e2 < dx;
		// diagonal: nicht zwischen zwei Wandecken hindurchsehen
		if (stepX && stepY
			&& GetMap()->GetField(pos.x + sx, pos.y, pos.z)->BlockedToWalk()
			&& GetMap()->GetField(pos.x, pos.y + sy, pos.z)->BlockedToWalk()) return false;
		if (stepX) { err -= dy; pos.x += sx; }
		if (stepY) { err += dx; pos.y += sy; }
		if ((pos.x != to.x || pos.y != to.y) && GetMap()->GetField(pos)->BlockedToWalk()) return false;
	}
	return true;
}

// Breitensuche: erster Schritt auf dem kürzesten Weg zum Ziel
bool CGame::FindPathStep(VEKTOR from, VEKTOR to, COMPASS_DIRECTION facing, bool levitate, VEKTOR& step) {
	static const int DX[4] = { 0, 1, 0, -1 }; // N, O, S, W
	static const int DY[4] = { -1, 0, 1, 0 };
	struct Node { VEKTOR pos, first; int length; };
	std::vector<Node> queue{ { from, from, 0 } };
	std::set<CField*> visited{ GetMap()->GetField(from) };

	for (size_t head = 0; head < queue.size(); head++) {
		Node node = queue[head];
		if (node.length >= MAX_PATH_LENGTH) continue;
		for (int i = 0; i < 4; i++) {
			int dir = (facing + i) % 4; // Blickrichtung bevorzugen
			VEKTOR next{ node.pos.x + DX[dir], node.pos.y + DY[dir], node.pos.z };
			CField* field = GetMap()->GetField(next);
			VEKTOR first = node.length == 0 ? next : node.first;
			if (next.x == to.x && next.y == to.y) {
				if (!CanMonsterEnter(field, levitate)) return false;
				step = first;
				return true;
			}
			if (!CanMonsterEnter(field, levitate) || field->GetMonsterGroup()) continue;
			if (visited.insert(field).second) {
				queue.push_back({ next, first, node.length + 1 });
			}
		}
	}
	return false;
}

// Nachbarfeld mit der frischesten Spur, die neuer ist als die auf dem eigenen Feld
bool CGame::FollowScent(VEKTOR from, bool levitate, VEKTOR& step) {
	auto scentAt = [this](CField* field) -> unsigned {
		auto it = m_scent.find(field);
		if (it == m_scent.end() || m_tick - it->second > SCENT_DURATION) return 0;
		return it->second;
	};
	static const int DX[4] = { 0, 1, 0, -1 };
	static const int DY[4] = { -1, 0, 1, 0 };

	unsigned best = scentAt(GetMap()->GetField(from));
	bool found = false;
	for (int dir = 0; dir < 4; dir++) {
		VEKTOR next{ from.x + DX[dir], from.y + DY[dir], from.z };
		CField* field = GetMap()->GetField(next);
		if (!CanMonsterEnter(field, levitate) || field->GetMonsterGroup()) continue;
		unsigned scent = scentAt(field);
		if (scent > best) {
			best = scent;
			step = next;
			found = true;
		}
	}
	return found;
}

// Reihenfolge: 1. Gruppe wahrgenommen, 2. Spur, 3. letzte bekannte Position
bool CGame::CanDetectHeroes(CGrpMonster* pGrpMon, const CMonsterConst& mc) {
	VEKTOR monPos = pGrpMon->GetVector();
	VEKTOR heroPos = GetMap()->GetHeroes()->GetVector();
	int dx = heroPos.x - monPos.x, dy = heroPos.y - monPos.y;
	int distance = abs(dx) + abs(dy);

	// Sichtkegel: 45 Grad links und rechts der Blickrichtung
	int ahead = 0, side = 0;
	switch (pGrpMon->GetDirection()) {
	case NORTH: ahead = -dy; side = abs(dx); break;
	case EAST: ahead = dx; side = abs(dy); break;
	case SOUTH: ahead = dy; side = abs(dx); break;
	case WEST: ahead = -dx; side = abs(dy); break;
	}
	bool inView = mc.side_attack || (ahead > 0 && side <= ahead);

	bool seen = inView && distance <= mc.sight_range;
	bool smelled = distance <= mc.smell_range;
	return (seen || smelled) && HasLineOfSight(monPos, heroPos);
}

bool CGame::ChooseMonsterStep(CGrpMonster* pGrpMon, const CMonsterConst& mc, VEKTOR& step) {
	VEKTOR monPos = pGrpMon->GetVector();
	VEKTOR heroPos = GetMap()->GetHeroes()->GetVector();
	bool levitate = mc.levitate;

	if (mc.move_dur == IMMOBILE) {
		if (CanDetectHeroes(pGrpMon, mc)) pGrpMon->TurnToHero(heroPos);
		return false;
	}

	if (CanDetectHeroes(pGrpMon, mc)) {
		pGrpMon->RememberTarget(heroPos);
		if (FindPathStep(monPos, heroPos, pGrpMon->GetDirection(), levitate, step)) return true;
		pGrpMon->TurnToHero(heroPos); // sichtbar, aber nicht erreichbar
		return false;
	}

	if (mc.smell_range > 0 && FollowScent(monPos, levitate, step)) return true;

	if (pGrpMon->HasTarget()) {
		VEKTOR target = pGrpMon->GetTarget();
		if (target.z == monPos.z && !CHelpfulValues::VectorEqual(target, monPos)
			&& FindPathStep(monPos, target, pGrpMon->GetDirection(), levitate, step)) return true;
		pGrpMon->ForgetTarget(); // angekommen oder kein Weg
	}
	return false;
}

void CGame::AddMoveSound(GameEvents& events, CGrpMonster* pGrpMon) {
	Sound sound;
	switch (pGrpMon->GetType()) {
	case SKELETON: sound = Sound::MoveSkeleton; break;
	case GIANT_SCORPION:
	case SCREAMER:
	case ROCKPILE:
	case MAGENTA_WORM:
	case PAINRAT:
	case RUSTER:
	case OITU: sound = Sound::MoveScreamer; break;
	case MUMMY:
	case GIGGLER:
	case TROLIN:
	case VEXIRK:
	case DEMON:
	case STONE_GOLEN: sound = Sound::MoveMummy; break;
	case WATER_ELEMENTAL:
	case SWAMP_SLIME: sound = Sound::MoveSwampSlime; break;
	case COUATL:
	case GIANT_WASP: sound = Sound::MoveGiantWasp; break;
	case RED_DRAGON: sound = Sound::MoveRedDragon; break;
	default: return; // z.B. Geist: lautlos
	}
	AddSound(events, sound, pGrpMon->GetVector());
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
	if (!CanMonsterEnter(pField, levitate) || pField->GetMonsterGroup()) {
		collision = true;
		return fromPos;
	}
	if (CHelpfulValues::VectorEqual(GetMap()->GetHeroes()->GetVector(), toPos)) return fromPos;
	collision = false;
	return toPos;
}
