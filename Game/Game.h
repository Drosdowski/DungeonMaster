#pragma once
#include "IWorld.h"
#include <vector>

class CField;
class CMagicMissile;
class CGrpMonster;

// Töne, die die Logik anfordert; abgespielt werden sie von der View.
enum class Sound
{
	ExplodingSpell,
	ExplodingFireball,
	HitWall,
	Door,
	AttackGiantScorpion,
	AttackGiggler,
	AttackMagentaWorm,
	AttackMummy,
	AttackPainRat,
	AttackRockpile,
	AttackScreamer,
	AttackSkeleton,
	AttackTrolin,
	AttackWaterElemental,
	MoveGiantWasp,
	MoveMummy,
	MoveRedDragon,
	MoveScreamer,
	MoveSkeleton,
	MoveSwampSlime
};

// Was in einem Tick passiert ist; Ton, Timer und Grafik bleiben Sache der View.
struct TickEvents
{
	bool wokeUp = false;
	bool championHurt = false;
	bool hitWall = false;
	std::vector<Sound> sounds; // in der Reihenfolge des Auftretens
};

class CGame
{
public:
	explicit CGame(IWorld& world) : m_world(world) {}

	void RequestMove(DIRECTION direction) { m_requestedMove = direction; }
	TickEvents Tick(bool executeMove);

private:
	void DropInventoryOfDeadHeroes(CGrpHeld* heroes, CField* field);
	void Walk(TickEvents& events);
	void MoveAnythingNearby(TickEvents& events);
	void MoveMissiles(const std::vector<VEKTOR>& area, TickEvents& events);
	// false: Geschoss wurde gelöscht
	bool MoveMissile(VEKTOR position, SUBPOS_ABSOLUTE posAbs, CMagicMissile* missile, TickEvents& events);

	void MoveMonsters(VEKTOR monsterPos, TickEvents& events);
	void MoveDoors(VEKTOR position, TickEvents& events);
	VEKTOR MonsterMoveOrAttack(CGrpMonster* group, TickEvents& events);
	boolean TryToAttack(CGrpMonster* group, int index, COMPASS_DIRECTION direction, int range, int power, int absDist, TickEvents& events);
	VEKTOR GrpMonsterWalkTo(VEKTOR fromPos, VEKTOR toPos, boolean& collision, bool levitate);

	IWorld& m_world;
	DIRECTION m_requestedMove = NIX;
};
