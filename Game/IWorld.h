#pragma once

class CGrpHeld;
class CDungeonMap;
class CField;
class CMovingObject;
class CMonsterInfos;

// Was die Spiellogik von der Welt braucht. Vorerst noch von CRaumView
// implementiert; die Methoden wandern schrittweise nach Game.
class IWorld
{
public:
	virtual ~IWorld() = default;

	virtual CGrpHeld* GetHeroes() = 0;
	virtual CDungeonMap* GetMap() = 0;
	virtual CMonsterInfos* GetMonsterInfos() = 0;
	virtual VEKTOR MoveDown(VEKTOR pos) = 0;

	// Schritte pro Feld, aufgerufen von CGame::MoveAnythingNearby
	virtual void FallingHeroes(VEKTOR heroPos) = 0;
	virtual void TeleportAll(VEKTOR position) = 0;
	virtual void PrepareMoveObjects(VEKTOR position) = 0;
	virtual void CheckFlyingItemCollisions(VEKTOR position) = 0;
	virtual void MoveItems(VEKTOR position) = 0;

	virtual CField* ChangeFieldWithTeleporter(CField*& field, SUBPOS_ABSOLUTE& subPos, COMPASS_DIRECTION& direction) = 0;
	virtual CField* ChangeFieldWithStairs(CField* field, CMovingObject* object, SUBPOS_ABSOLUTE& subPos) = 0;

	virtual void TriggerActuatorsNearby() = 0;

	virtual VEKTOR GrpHeroWalkTo(VEKTOR to, boolean& collision) = 0;
	virtual bool OnStairs() = 0;
	virtual void TriggerMoveAnimation() = 0;
};
