#pragma once

class CGrpHeld;
class CDungeonMap;

// Was die Spiellogik von der Welt braucht. Vorerst noch von CRaumView
// implementiert; die Methoden wandern schrittweise nach Game.
class IWorld
{
public:
	virtual ~IWorld() = default;

	virtual CGrpHeld* GetHeroes() = 0;
	virtual CDungeonMap* GetMap() = 0;

	virtual void MoveAnythingNearby() = 0;
	virtual void TriggerActuatorsNearby() = 0;

	virtual VEKTOR GrpHeroWalkTo(VEKTOR to, boolean& collision) = 0;
	virtual bool OnStairs() = 0;
	virtual void TriggerMoveAnimation() = 0;
};
