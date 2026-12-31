#pragma once
#include <deque>
#include <memory>
#include <map>
#include <set>
#include <vector>
#include "..\Items\CActuator.h"
#include "..\CalculationHelper\CHelpfulValues.h"

class CField;
class CMagicMissile;
class CGrpMonster;
class CGrpHeld;
class CDungeonMap;
class CItemInfos;
class CAttackInfos;
class CMonsterInfos;
class CMonsterConst;
class CMovingObject;
class CItem;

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
	MoveSwampSlime,
	FallingAndDying,
	Teleporting,
	BlowHorn,
	WarCry,
	Swallowing
};

// Was in einem Tick passiert ist; Ton, Timer und Grafik bleiben Sache der View.
struct SoundEvent
{
	Sound sound;
	int volume; // 1..1000, nach Entfernung zur Gruppe
};

struct GameEvents
{
	bool wokeUp = false;
	bool championHurt = false;
	bool hitWall = false;
	bool moved = false; // für die Laufanimation
	std::vector<SoundEvent> sounds; // in der Reihenfolge des Auftretens
};

// Spielwelt und Spielregeln. Kennt weder Fenster noch Grafik noch Ton.
class CGame
{
public:
	CGame();
	~CGame();

	void Load();

	CDungeonMap* GetMap() { return m_pMap.get(); }
	CGrpHeld* GetHeroes();
	CItemInfos* GetItemInfos() { return m_pItemInfos.get(); }
	CAttackInfos* GetAttackInfos() { return m_pAttackInfos.get(); }
	CMonsterInfos* GetMonsterInfos() { return m_pMonsterInfos.get(); }

	// Eingaben
	void RequestMove(DIRECTION direction) { m_requestedMove = direction; }
	GameEvents Tick(bool executeMove);
	GameEvents DoActionForChosenHero(CGrpHeld* heroes, int actionId);
	void OnTrigger();

	// Magie
	bool SelectCaster(int heroId);
	void AddRune(int runeId);
	void UndoRune();
	void CastSpell();

	// Gruppe
	void ChooseHeroForAction(int heroId);
	void PassAction();
	void RecruitHero(int number);
	bool ToggleBackpack(); // true: Rucksack wurde geschlossen
	void WakeUp();

	// Klicks in die Welt
	bool UseWallActuator(std::deque<CActuator*>& actuators, COMPASS_DIRECTION dir, GameEvents& events); // true: Aktuatoren weiterdrehen
	void UseFloor(SUBPOS region);
	void UseAlcove(CField* field, COMPASS_DIRECTION dir);
	GameEvents ThrowItemInHand(SUBPOS region);
	void PressDoorButton(CField* field);

	// Inventar und Items des aktiven Champions
	void ActivateHero(int heroId);
	GameEvents UseItemOnMouth(); // essen oder trinken
	GameEvents UseFountain();    // trinken oder Gefäß füllen
	void SwapBackpackSlot(int slot);
	void SwapContainerSlot(int slot); // Behälter in der Aktionshand
	void SwapHeroHand(int hand, int heroId);
	void Sleep();
	void Save();

	CField* ChangeFieldWithTeleporter(CField*& field, SUBPOS_ABSOLUTE& subPos, COMPASS_DIRECTION& direction);
	CField* ChangeFieldWithStairs(CField* field, CMovingObject* object, SUBPOS_ABSOLUTE& subPos);

private:
	static const int MAX_PATH_LENGTH = 20; // Schritte, die ein Monster vorausplant
	static const int IMMOBILE = 255; // move_dur: Monster kann sich nicht bewegen
	static const unsigned TORCH_BURN_TICKS = 360; // Ticks je Ladung (ca. 1 min, volle Fackel 15 min)
	static const unsigned SCENT_DURATION = 180; // Ticks, so lange ist eine Spur zu riechen (ca. 30 s)
	static const int HEARING_RANGE = 6; // Felder; weiter entfernt ist nichts zu hören
	void AddSound(GameEvents& events, Sound sound, VEKTOR source);

	// Druckplatten
	bool IsPlatePressed(CField* field, CActuator* actuator, VEKTOR heroPos);
	void StorePlateState(CField* field, VEKTOR heroPos);

	// Schalter und Schlösser
	void InvokeRemoteWallActuator(CActuator* activeActuator, CActuator* nextActuator, GameEvents& events);
	int GetDataId(CItem* item);
	int calcDataId(int sheet, int offset);

	// Tick und Gruppe
	void DropInventoryOfDeadHeroes(CGrpHeld* heroes, CField* field);
	void Walk(GameEvents& events);
	void FallingHeroes(VEKTOR heroPos, GameEvents& events);
	VEKTOR GrpHeroWalkTo(VEKTOR to, boolean& collision);
	bool OnStairs();
	VEKTOR MoveDown(VEKTOR pos);
	VEKTOR MoveUp(VEKTOR pos);

	// Welt
	void MoveAnythingNearby(GameEvents& events);
	void MoveMissiles(const std::vector<VEKTOR>& area, GameEvents& events);
	// false: Geschoss wurde gelöscht
	bool MoveMissile(VEKTOR position, SUBPOS_ABSOLUTE posAbs, CMagicMissile* missile, GameEvents& events);
	void PrepareMoveObjects(VEKTOR pos);
	void CheckFlyingItemCollisions(VEKTOR pos);
	void MoveItems(VEKTOR pos, GameEvents& events);

	// Monster und Türen
	void MoveMonsters(VEKTOR monsterPos, GameEvents& events);
	void MoveDoors(VEKTOR position, GameEvents& events);
	VEKTOR MonsterMoveOrAttack(CGrpMonster* group, GameEvents& events);
	boolean TryToAttack(CGrpMonster* group, int index, COMPASS_DIRECTION direction, int range, int power, int absDist, GameEvents& events);
	VEKTOR GrpMonsterWalkTo(VEKTOR fromPos, VEKTOR toPos, boolean& collision, bool levitate);

	// Wahrnehmung und Wegsuche
	bool CanMonsterEnter(CField* field, bool levitate);
	bool HasLineOfSight(VEKTOR from, VEKTOR to);
	bool FindPathStep(VEKTOR from, VEKTOR to, COMPASS_DIRECTION facing, bool levitate, VEKTOR& step);
	bool FollowScent(VEKTOR from, bool levitate, VEKTOR& step);
	bool CanDetectHeroes(CGrpMonster* group, const CMonsterConst& mc);
	bool ChooseMonsterStep(CGrpMonster* group, const CMonsterConst& mc, VEKTOR& step);
	void AddMoveSound(GameEvents& events, CGrpMonster* group);

	// Trigger
	void TeleportAll(VEKTOR pos, GameEvents& events);
	void TriggerActuatorsNearby(GameEvents& events);
	void TriggerPassiveActuators(VEKTOR fieldPos, VEKTOR heroPos, bool nearParty, GameEvents& events);
	void TriggerPassiveActuator(VEKTOR heroPos, CField* field, CActuator* actuator, bool nearParty, GameEvents& events);
	void TriggerTarget(CField* target, CActuator* actuator, boolean breached, GameEvents& events);
	void TriggerDoor(CField* target, CActuator::ActionTypes type, boolean breached);
	void TriggerPit(CField* target, CActuator::ActionTypes type, boolean breached);
	void TriggerTeleport(CField* target, CActuator::ActionTypes type, boolean breached, boolean rotate, GameEvents& events);
	void TriggerTrickwall(CField* target, CActuator::ActionTypes type, boolean breached);
	void TriggerTargetActuator(CField* target, CActuator* actuator, boolean breached);
	void CheckOtherDelays(VEKTOR fieldPos, GameEvents& events);

	// Reihenfolge wichtig: die Karte wird vor den Infos zerstört
	std::unique_ptr<CItemInfos> m_pItemInfos;
	std::unique_ptr<CAttackInfos> m_pAttackInfos;
	std::unique_ptr<CMonsterInfos> m_pMonsterInfos;
	std::unique_ptr<CDungeonMap> m_pMap;
	CHelpfulValues m_values;
	std::set<int> m_primedLevels;
	std::map<CField*, bool> m_platePressed; // Zustand der Druckplatten im letzten Tick
	DIRECTION m_requestedMove = NIX;
	std::map<CField*, unsigned> m_scent; // Feld -> Tick, an dem die Gruppe zuletzt dort war
	unsigned m_tick = 0;
};
