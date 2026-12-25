#pragma once
#include "IWorld.h"
#include <vector>

class CField;
class CMagicMissile;

// Töne, die die Logik anfordert; abgespielt werden sie von der View.
enum class Sound
{
	ExplodingSpell,
	ExplodingFireball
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
	void MoveMissilesAt(VEKTOR position, SUBPOS_ABSOLUTE posAbs, TickEvents& events);
	// false: Geschoss wurde gelöscht
	bool MoveMissile(VEKTOR position, SUBPOS_ABSOLUTE posAbs, CMagicMissile* missile, TickEvents& events);

	IWorld& m_world;
	DIRECTION m_requestedMove = NIX;
};
