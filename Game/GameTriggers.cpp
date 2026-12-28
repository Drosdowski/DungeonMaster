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

void CGame::TriggerActuatorsNearby(GameEvents& events) {
	VEKTOR held = m_pMap->GetHeroes()->GetVector();
	int width = m_pMap->GetMaxWidth(held.z);
	int height = m_pMap->GetMaxHeight(held.z);

	// Beim ersten Besuch einer Ebene die Gewichte nur merken: was schon auf einer
	// Druckplatte liegt, soll sie nicht auslösen.
	if (m_primedLevels.insert(held.z).second) {
		for (int i = 0; i < width; i++) {
			for (int j = 0; j < height; j++) {
				m_pMap->GetField(VEKTOR{ i, j, held.z })->StoreCurrentWeight(held);
			}
		}
	}

	for (int i = 0; i < width; i++) {
		for (int j = 0; j < height; j++) {
			// Gates und Geschosswerfer reagieren weiterhin nur in der Nähe der Gruppe
			bool nearParty = i >= held.x - 4 && i < held.x + 4 && j >= held.y - 4 && j < held.y + 4;
			TriggerPassiveActuators(VEKTOR{ i, j, held.z }, held, nearParty, events);
			CheckOtherDelays(VEKTOR{ i, j, held.z }, events);
		}
	}
}

void CGame::TriggerPassiveActuators(VEKTOR fieldPos, VEKTOR heroPos, bool nearParty, GameEvents& events) {
	CField* field = m_pMap->GetField(fieldPos);
	std::deque<CActuator*> actuatorsAtPosition;

	for (int direction = 0; direction < 4; direction++) {
		// Alle Aktuatoren sammeln, egal welche Position. Aber je Position nur den jeweils ersten.
		std::deque<CActuator*> actuators = field->GetActuator((COMPASS_DIRECTION)direction);
		if (!actuators.empty()) {
			actuatorsAtPosition.push_back(actuators[0]);
		}
	}

	if (!actuatorsAtPosition.empty()) {
		TriggerPassiveActuator(heroPos, field, actuatorsAtPosition[0], nearParty, events);
		field->StoreCurrentWeight(heroPos);
	}

}

void CGame::TriggerPassiveActuator(VEKTOR heroPos, CField* field, CActuator* actuator, bool nearParty, GameEvents& events) {
	if (!actuator->delayDone()) {
		actuator->decreaseDelay();
		return;
	}
	VEKTOR source = field->HolePos();
	VEKTOR target = actuator->GetType() != CActuator::Inactive && actuator->GetActionTarget() == CActuator::ActionTarget::Remote ? actuator->GetTarget() : source;
	CField* pTargetField = m_pMap->GetField(target);
	double critWeight = actuator->GetCriticalWeigth();
	bool isWall = field->HoleTyp() == FeldTyp::WALL;
	bool criticalWeightBreached = !isWall && field->CriticalWeightBreached(heroPos, critWeight);
	bool criticalWeightGone = !isWall && field->CriticalWeightGone(heroPos, critWeight);
	switch (actuator->GetType()) { // TODO: Unterscheidung 1,2,3 monster / items / etc
	case CActuator::PressurePadTPCI:
	case CActuator::PressurePadTPC:
	case CActuator::PressurePadP:
		if (criticalWeightBreached || criticalWeightGone) {
			TriggerTarget(pTargetField, actuator, criticalWeightBreached, events);
			actuator->resetDelay();
			//if (actuator->GetType() != CActuator::PressurePadP) // wtf?
			//{ 
			field->RotateActuators(actuator->GetPosition());
			//}
		}
		break;
	case CActuator::Gate:
		if (!nearParty) return;
		if (field->BlockedToWalk()) { // Wall => Switch, no Pressure Pad
			//if (actuator->GetType()  == CActuator::Hold) 
			return;
		}
		TriggerTarget(pTargetField, actuator, true, events);
		actuator->resetDelay();
		field->RotateActuators(actuator->GetPosition());
		break;
	case CActuator::MissileShooter:
	case CActuator::DoubleMissileShooter:
		if (nearParty && actuator->IsActive())
		{
			if (isWall) {
				CMagicMissile::MagicMissileType missileType;
				if (actuator->GetData() == 0)
				{
					missileType = CMagicMissile::Fireball;
				}
				else if (actuator->GetData() == 7) {
					missileType = CMagicMissile::Poison;
				}
				else {
					assert(false);
				}
				COMPASS_DIRECTION dir = actuator->GetPosition();
				int power = actuator->GetPower();
				CMagicMissile* firstMissile = new CMagicMissile(missileType, power, source);
				VEKTOR force = CHelpfulValues::MakeVektor(dir, power * 4);
				firstMissile->m_flyForce = force;
				field->CastMissile(firstMissile, CHelpfulValues::GetFirstPositionFromDirection(dir));

				CMagicMissile* secondMissile = new CMagicMissile(missileType, power, source); // todo memory leak here
				secondMissile->m_flyForce = force;
				field->CastMissile(secondMissile, CHelpfulValues::GetSecondPositionFromDirection(dir));
				actuator->resetDelay();
				actuator->Deactivate();
			}
			else {
				// todo check possession...
				// assert(false);
			}
		}
	}
}

void CGame::TriggerTarget(CField* pTargetField, CActuator* actuator, boolean criticalWeightBreached, GameEvents& events) {
	CActuator::ActionTypes type = actuator->GetActionType();

	TriggerDoor(pTargetField, type, criticalWeightBreached);
	TriggerPit(pTargetField, type, criticalWeightBreached);
	TriggerTrickwall(pTargetField, type, criticalWeightBreached);
	TriggerTeleport(pTargetField, type, criticalWeightBreached, true, events);
	TriggerTargetActuator(pTargetField, actuator, criticalWeightBreached); // i.e. Missile Launcher
}

void CGame::TriggerDoor(CField* pTargetField, CActuator::ActionTypes type, boolean criticalWeightBreached) {
	CDoor* pDoor = pTargetField->HoleDoor(); // todo das kann nicht nur eine Tür treffen!
	if (pDoor != NULL) {
		switch (type)
		{
		case CActuator::Set:
			if (criticalWeightBreached) {
				pDoor->Open();
			}
			break;
		case CActuator::Toggle:
			if (criticalWeightBreached) {
				pDoor->Toggle();
			}
			break;
		case CActuator::Clear:
			if (criticalWeightBreached) {
				pDoor->Close(); // TODO ???
			}
			break;
		case CActuator::Hold:
			pDoor->Toggle(); // toggle für stein auf platte - loop?
			break;
		}
	}
}

void CGame::TriggerPit(CField* pTargetField, CActuator::ActionTypes type, boolean criticalWeightBreached) {
	CPit* pPit = pTargetField->HolePit();
	if (pPit) {
		switch (type)
		{
		case CActuator::Set:
			if (criticalWeightBreached) {
				pPit->Open(0);
			}
			break;
		case CActuator::Toggle:
			if (criticalWeightBreached) {
				pPit->Toggle();
			}
			break;
		case CActuator::Clear:
			if (criticalWeightBreached) {
				pPit->Close(0);
			}
			break;
		case CActuator::Hold:
			pPit->Toggle();
			break;
		}
	}
}

void CGame::TriggerTeleport(CField* pTargetField, CActuator::ActionTypes type, boolean criticalWeightBreached, boolean triggerRotate, GameEvents& events) {
	CGrpHeld* pGrpHeroes = m_pMap->GetHeroes();
	VEKTOR heroPos = pGrpHeroes->GetVector(); // Namen angleichen - HolePos etc
	CTeleporter* pTeleport = pTargetField->HoleTeleporter();
	VEKTOR newPos = heroPos;
	if (pTeleport != NULL) {
		switch (type)
		{
		case CActuator::Set:
			if (criticalWeightBreached) {
				pTeleport->setOpen(CTeleporter::Active, 0);
				if (pTeleport->Trigger(m_pMap.get(), pTargetField->HolePos(), triggerRotate)) {
					AddSound(events, Sound::Teleporting, pTargetField->HolePos());
				}
			}
			break;
		case CActuator::Toggle:
			if (criticalWeightBreached) {
				pTeleport->toggleOpen();
				if (pTeleport->isOpen()) {
					if (pTeleport->Trigger(m_pMap.get(), pTargetField->HolePos(), triggerRotate)) {
						AddSound(events, Sound::Teleporting, pTargetField->HolePos());
					}
				}
			}
			break;
		case CActuator::Clear:
			if (criticalWeightBreached) {
				pTeleport->setOpen(CTeleporter::Inactive, 0);
			}
			break;
		case CActuator::Hold:
			if (pTeleport->Trigger(m_pMap.get(), pTargetField->HolePos(), triggerRotate)) {
				AddSound(events, Sound::Teleporting, pTargetField->HolePos());
			}
			break;
		}
	}
}

void CGame::TriggerTrickwall(CField* pTargetField, CActuator::ActionTypes type, boolean criticalWeightBreached)
{
	CTrickWall* pTWall = pTargetField->HoleTrickWall();
	if (pTWall) {
		switch (type)
		{
		case CActuator::Set:
			if (criticalWeightBreached) {
				pTWall->Open(0);
			}
			break;
		case CActuator::Toggle:
			if (criticalWeightBreached) {
				pTWall->Toggle();
			}
			break;
		case CActuator::Clear:
			if (criticalWeightBreached) {
				pTWall->Close(0);
			}
			break;
		case CActuator::Hold:
			pTWall->Toggle();
			break;
		}
	}
}

void CGame::TriggerTargetActuator(CField* pTargetField, CActuator* sourceActuator, boolean criticalWeightBreached) {
	std::deque<CActuator*> targetActuators = pTargetField->GetActuator(sourceActuator->GetDirection());
	if (targetActuators.size() > 0)
	{
		CActuator* targetActuator = targetActuators.back();
		CActuator::ActionTypes targetType = targetActuator->GetActionType();
		switch (targetType)
		{
		case CActuator::Set:
			if (criticalWeightBreached) {
				targetActuator->Activate();
			}
			break;
		case CActuator::Toggle:
			if (criticalWeightBreached) {
				if (targetActuator->IsActive())
				{
					targetActuator->Deactivate();
				}
				else {
					targetActuator->Activate();
				}
			}
			break;
		case CActuator::Clear:
			if (criticalWeightBreached) {
				targetActuator->Deactivate();
			}
			break;
		case CActuator::Hold:
			targetActuator->Activate();
			break;
		}
	}

}

void CGame::CheckOtherDelays(VEKTOR fieldPos, GameEvents& events) {
	CField* field = m_pMap->GetField(fieldPos);
	CTeleporter* tele = field->HoleTeleporter();
	if (tele) {
		if (!tele->openDelayDone()) {
			tele->decreaseOpenDelay();
			if (tele->openDelayDone()) {
				if (tele->Trigger(m_pMap.get(), fieldPos, true)) {
					AddSound(events, Sound::Teleporting, fieldPos);
				}
			}
		}
		if (!tele->closeDelayDone()) {
			tele->decreaseCloseDelay();
		}
	}
	CTrickWall* twall = field->HoleTrickWall();
	if (twall) {
		if (!twall->openDelayDone()) {
			twall->decreaseOpenDelay();
		}
		if (!twall->closeDelayDone()) {
			twall->decreaseCloseDelay();
		}
	}
	CPit* pit = field->HolePit();
	if (pit) {
		if (!pit->openDelayDone()) {
			pit->decreaseOpenDelay();
			if (pit->openDelayDone()) {
				// todo FallingHeroes(fieldPos, events);
			}
		}
		if (!pit->closeDelayDone()) {
			pit->decreaseCloseDelay();
		}
	}
}

void CGame::TeleportAll(VEKTOR heroPos, GameEvents& events) {
	CField* field = m_pMap->GetField(heroPos);
	CTeleporter* pTeleporter = field->HoleTeleporter();
	if (pTeleporter) {
		if (pTeleporter->getScope() == TeleporterAttributes::Scope::Items_Party ||
			pTeleporter->getScope() == TeleporterAttributes::Scope::All) {

			if (pTeleporter->Trigger(m_pMap.get(), heroPos, false)) {
				AddSound(events, Sound::Teleporting, heroPos);
			}
		}

	}
}

CField* CGame::ChangeFieldWithTeleporter(CField*& pField, SUBPOS_ABSOLUTE& subPos, COMPASS_DIRECTION& direction) {
	CTeleporter* tp = pField->HoleTeleporter();

	if (tp && tp->isOpen()) {
		COMPASS_DIRECTION dir = tp->getTargetDirection();
		if (tp->getRotationType() == TeleporterAttributes::RotationType::Absolute) {
			switch (tp->getRotation()) {
			case 0:
				direction = NORTH; break;
			case 90:
				direction = EAST; break;
			case 180:
				direction = SOUTH; break;
			case 270:
				direction = WEST; break;
			}
		}
		else { // relativ
			switch (tp->getRotation()) {
			case 0:
				break;
			case 90:
				subPos = CHelpfulValues::RightFrom(subPos); break;
			case 180:
				subPos = CHelpfulValues::RightFrom(CHelpfulValues::RightFrom(subPos)); break;
			case 270:
				subPos = CHelpfulValues::LeftFrom(subPos); break;
			}
		}

		pField = m_pMap->GetField(tp->getTargetField());
	}
	return pField;
}

CField* CGame::ChangeFieldWithStairs(CField* pField, CMovingObject* pItem, SUBPOS_ABSOLUTE& subPos) {
	CStairs* stair = pField->HoleStairs();
	if (stair) {
		// In Treppe: Flug zu Ende
		// Falls Treppe runter: Item fliegt runter!
		if (stair->GetType() == CStairs::StairType::DOWN) {
			VEKTOR oben = pField->HolePos();
			VEKTOR unten = MoveDown(oben);
			pField = m_pMap->GetField(unten);
			CStairs* stairEnd = pField->HoleStairs();
			COMPASS_DIRECTION sourceDir = CHelpfulValues::OppositeDirection(stair->StairExit());
			COMPASS_DIRECTION targetDir = stairEnd->StairExit(); // N E S W
			if (sourceDir > targetDir) {
				for (int t = 0; t < (sourceDir - targetDir); t++)
					subPos = CHelpfulValues::LeftFrom(subPos);
			}
			else if (sourceDir < targetDir) {
				for (int t = 0; t < (targetDir - sourceDir); t++)
					subPos = CHelpfulValues::RightFrom(subPos);
			}
		}
		else {
			subPos = CHelpfulValues::FindNextSubposWithoutFieldChange(subPos, VEKTOR{ -pItem->m_flyForce.x, -pItem->m_flyForce.y, 0 });
		}
		pItem->m_flyForce = { 0,0,0 };
	}
	return pField;
}

void CGame::OnTrigger()
{
	// Hier werden sämtliche Trigger angestoßen: Schalter, Türen, etc.

	int x = m_pMap->GetHeroes()->GetVector().x;
	int y = m_pMap->GetHeroes()->GetVector().y;
	int z = m_pMap->GetHeroes()->GetVector().z;

	COMPASS_DIRECTION richt = m_pMap->GetHeroes()->GetDirection();
	int addx = x + m_values.m_sty[richt];
	int addy = y - m_values.m_stx[richt];
	CField* feld = m_pMap->GetField(addx, addy, z);
	int iFeld = feld->HoleTyp();

	// Testweise. Space = Wand vor Spieler erzeugen/löschen

	if (iFeld == FeldTyp::WALL)
	{
		//CFieldDecoration* deco = (feld->HoleDeko(CHelpfulValues::OppositeDirection(richt)));
		//if (deco->GetDecoType() == Switch) {
			//deco->SetState(1 - deco->GetState());
			//m_pDoc->PlayDMSound("C:\\Source\\C++\\DM\\sound\\DMCSB-SoundEffect-Switch.mp3");
		//} else if	(deco->GetDecoType() == Fountain) {
			//m_pMap->GetHeroes()->DrinkFountain();
		//}
		feld->SetType(FeldTyp::EMPTY);
	}
	else if (iFeld == FeldTyp::DOOR)
	{
		CDoor* door = feld->HoleDoor();
		if (door) {
			door->Toggle();
		}
	}
	else
		feld->SetType(FeldTyp::WALL);
}
