#pragma once
#include "IWorld.h"

class CField;

// Was in einem Tick passiert ist; Ton, Timer und Grafik bleiben Sache der View.
struct TickEvents
{
	bool wokeUp = false;
	bool championHurt = false;
	bool hitWall = false;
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

	IWorld& m_world;
	DIRECTION m_requestedMove = NIX;
};
