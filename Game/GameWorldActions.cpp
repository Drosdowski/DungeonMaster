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
#include "..\Items\Cloth.h"
#include "..\Items\Scroll.h"
#include "..\Items\CMiscellaneous.h"
#include "..\Items\Text.h"

void CGame::UseFloor(SUBPOS itemRegionClicked) {
	CGrpHeld* grpHelden = GetHeroes();
	CItem* pItemInHand = grpHelden->GetItemInHand();

	COMPASS_DIRECTION groupDirection = grpHelden->GetDirection();
	SUBPOS_ABSOLUTE itemRegionReal = CHelpfulValues::GetRelativeSubPosActive(itemRegionClicked, groupDirection);
	CItem* topItem = NULL;
	if (itemRegionClicked == LINKSBACK || itemRegionClicked == RECHTSBACK)
	{
		CField* FeldVorHeld = GetMap()->GetField(CHelpfulValues::GetNextFieldKoord(VORWAERTS, grpHelden->GetDirection(), 1, grpHelden->GetVector()));
		if (FeldVorHeld && !FeldVorHeld->BlockedToPut())
		{
			if (pItemInHand == NULL)
				topItem = FeldVorHeld->TakeItem(itemRegionReal);
			else {
				FeldVorHeld = ChangeFieldWithTeleporter(FeldVorHeld, itemRegionReal, groupDirection);
				grpHelden->DrehenAbsolut(groupDirection);
				grpHelden->ChangeCompass();

				FeldVorHeld = ChangeFieldWithStairs(FeldVorHeld, pItemInHand, itemRegionReal);

				FeldVorHeld->PutItem(pItemInHand, itemRegionReal);
				grpHelden->EmptyHand();
			}

		}
	}
	else if (itemRegionClicked == LINKSFRONT || itemRegionClicked == RECHTSFRONT) {
		CField* FeldUnterHeld = GetMap()->GetField(grpHelden->GetVector());
		if (FeldUnterHeld)
		{
			if (pItemInHand == NULL)
				topItem = FeldUnterHeld->TakeItem(itemRegionReal);
			else {
				FeldUnterHeld->PutItem(pItemInHand, itemRegionReal);
				grpHelden->EmptyHand();
			}
		}
	}
	if (itemRegionClicked != NONE && topItem) {
		grpHelden->TakeItemInHand(topItem);
	}

}

GameEvents CGame::ThrowItemInHand(SUBPOS airRegionClicked) {
	GameEvents events;
	CGrpHeld* grpHelden = GetHeroes();
	CItem* pItemInHand = grpHelden->GetItemInHand();
	if (pItemInHand != NULL) {
		if (airRegionClicked != NONE) {
			CField* FeldVorHeld = GetMap()->GetField(CHelpfulValues::GetNextFieldKoord(VORWAERTS, grpHelden->GetDirection(), 1, grpHelden->GetVector()));
			if (FeldVorHeld) {
				if (FeldVorHeld->BlockedToWalk()) {
					// skip, nix.
				}
				else
				{
					COMPASS_DIRECTION grpDir = grpHelden->GetDirection();
					SUBPOS_ABSOLUTE itemRegionReal = CHelpfulValues::GetRelativeSubPosActive(airRegionClicked, grpDir);
					VEKTOR force = CHelpfulValues::MakeVektor(grpDir, 6);
					GetMap()->GetField(grpHelden->GetVector())->ThrowItem(pItemInHand, itemRegionReal, force);
					AddSound(events, Sound::AttackSkeleton, grpHelden->GetVector());
					grpHelden->GetActiveHero()->setDelay(4);
					grpHelden->EmptyHand();
				}
			}

		}
	}
	return events;
}

bool CGame::UseWallActuator(std::deque<CActuator*>& actuators, COMPASS_DIRECTION dir, GameEvents& events) {
	CGrpHeld* grpHelden = GetHeroes();

	std::deque<CActuator*> actuatorsAtPosition;
	COMPASS_DIRECTION pos;
	for (CActuator* actuator : actuators) {
		// Alle Aktuatoren sammeln, die an der angeschauten Position sind.
		pos = actuator->GetPosition();
		if (pos == dir) {
			actuatorsAtPosition.push_back(actuator);
		}

	}
	if (actuatorsAtPosition.size() > 0)
		{
			CActuator* currentActuator = actuatorsAtPosition.back();
			if (!currentActuator->IsActive()) return false;

			CActuator* nextActuator = actuatorsAtPosition.front();

			CActuator::ActuatorType type = currentActuator->GetType();
			CActuator::ActionTarget actionTarget = currentActuator->GetActionTarget();
			CItem* itemInHand = grpHelden->GetItemInHand();
			CField* FeldVorHeld = GetMap()->GetField(CHelpfulValues::GetNextFieldKoord(VORWAERTS, grpHelden->GetDirection(), 1, grpHelden->GetVector()));
			SUBPOS_ABSOLUTE posActuator = (SUBPOS_ABSOLUTE)dir;
			std::deque<CItem*> itemsInWall = FeldVorHeld->GetItem(posActuator);
			int data = currentActuator->GetData();
			bool matchingItemInHand = itemInHand ? data == GetDataId(itemInHand) : NULL;


			if (type == CActuator::PressurePadTPCI) {
				// Schalter, keine Druckplatte, da Klick
				InvokeRemoteWallActuator(currentActuator, nextActuator, events);
				return true; // RotateActuators
			}
			else if (type == CActuator::Slot /* || type == 3 */) {
				// Item Receiver - Lock / ... ?
				if (matchingItemInHand) {
					// Match !
					if (currentActuator->GetActionTarget() == CActuator::Remote) {
						InvokeRemoteWallActuator(currentActuator, nextActuator, events);
					}
					else assert(false); // todo ...

					if (type == 4)
					{
						grpHelden->EmptyHand();
						delete (itemInHand);
					}
					if (currentActuator->IsOnceOnly()) {
						currentActuator->Deactivate();
					}
					return true; // RotateActuators
				}
			}
			else if (type == CActuator::Storage || type == CActuator::Inactive)
			{
				if (currentActuator->GetGraphic() == 11) {
					GameEvents fountain = UseFountain();
					events.sounds.insert(events.sounds.end(), fountain.sounds.begin(), fountain.sounds.end());
				}
				else {
					if (itemInHand == NULL) {
						CItem* item = FeldVorHeld->TakeItem(posActuator);
						if (item != NULL) {
							grpHelden->TakeItemInHand(item);
							if (!nextActuator->IsOnceOnly()) {
								// Torch Holder => Empty holder = Item gone
								//InvokeRemoteActuator(currentActuator, nextActuator);
								FeldVorHeld->RotateActuators(dir);
							}
						}
						return false;
					}
					else {
						// Fackelhalter: nach dem Leeren liegt der Storage-Aktuator nicht mehr oben,
						// deshalb an dieser Wandseite nach ihm suchen
						CActuator* storage = NULL;
						for (CActuator* a : actuatorsAtPosition) {
							if (a->GetType() == CActuator::Storage) storage = a;
						}
						bool fits = storage
							? itemsInWall.empty() && (storage->GetData() == 0 || storage->GetData() == GetDataId(itemInHand))
							: data == 0 || matchingItemInHand;
						if (!fits) return false;

						FeldVorHeld->PutItem(itemInHand, posActuator);
						grpHelden->EmptyHand();
						if (!nextActuator->IsOnceOnly()) {
							// Torch Holder => Empty holder = Item gone
							FeldVorHeld->RotateActuators(dir);
						}
						return false;
					}
				}

			}
			else if (type == CActuator::ChampionMirror) {
				int heroId = data;

				CField* field = GetMap()->GetField(grpHelden->GetVector());
				CString text = field->GetFirstText(0)->GetText();
				// CBitmap* pic = m_pPictures->DrawHeroPic(data);			

				grpHelden->RessurectHero(text, heroId);
				currentActuator->Deactivate();
			}
			else {
				// Alkoven & co
				if (itemInHand == NULL) {
					if (itemsInWall.size() > 0) {
						grpHelden->TakeItemInHand(FeldVorHeld->TakeItem(posActuator));
					}
				}
				else {
					FeldVorHeld->PutItem(itemInHand, posActuator);
					grpHelden->EmptyHand();
					if (data > 0 && matchingItemInHand) {
						InvokeRemoteWallActuator(currentActuator, nextActuator, events);
						return true; // RotateActuators
					}
				}
			}
		}
	return false;
}

void CGame::InvokeRemoteWallActuator(CActuator* activeActuator, CActuator* nextActuator, GameEvents& events) {
	// nextActuator ist NULL, wenn ein volles Gate auslöst
	VEKTOR target = activeActuator->GetActionTarget() == CActuator::ActionTarget::Remote || !nextActuator
		? activeActuator->GetTarget() : nextActuator->GetTarget();
	CField* pTargetField = GetMap()->GetField(target);
	std::deque<CActuator*> pTargetActuators;
	CDoor* door;
	CPit* pit;
	CTrickWall* trickwall;
	CTeleporter* port;

	switch (pTargetField->HoleTyp()) {
	case FeldTyp::DOOR:
		door = pTargetField->HoleDoor();
		if (activeActuator->GetActionType() == CActuator::Toggle) door->Toggle();
		if (activeActuator->GetActionType() == CActuator::Set) door->Open();
		if (activeActuator->GetActionType() == CActuator::Hold) door->Open(); // triggered by Gate
		if (activeActuator->GetActionType() == CActuator::Clear) door->Close();
		break;
	case FeldTyp::PIT:
		pit = pTargetField->HolePit();
		if (activeActuator->GetActionType() == CActuator::Toggle) pit->Toggle();
		if (activeActuator->GetActionType() == CActuator::Set) {
			pit->Close(0);
		}
		if (activeActuator->GetActionType() == CActuator::Hold) pit->Open(0); // triggered by Gate
		if (activeActuator->GetActionType() == CActuator::Clear) {
			pit->Close(0);
			if (nextActuator && activeActuator->Action() == -1 && nextActuator->Action() == -1)
			{
				// reactivate with delay
				pit->Open(nextActuator->GetDelay());
			}
		}
		break;
	case FeldTyp::TELEPORT:
		port = pTargetField->HoleTeleporter();
		if (port->getScope() == TeleporterAttributes::None) {
			port->setOpen(CTeleporter::Active, 0);
			if (port->Trigger(GetMap(), target, true)) {
				AddSound(events, Sound::Teleporting, target);
			}
			if (nextActuator && activeActuator->Action() == -1 && nextActuator->Action() == -1)
			{
				// reactivate with delay
				port->setOpen(CTeleporter::Inactive, nextActuator->GetDelay());
			}
		}
		else {
			port->setOpen(CTeleporter::Inactive, 0);
		}
		break;
	case FeldTyp::TRICKWALL:
		trickwall = pTargetField->HoleTrickWall();
		if (activeActuator->GetActionType() == CActuator::Toggle) trickwall->Toggle();
		if (activeActuator->GetActionType() == CActuator::Set) {
			trickwall->Open(0);
			if (activeActuator->Action() == -1 && (nextActuator == NULL || nextActuator->Action() == -1) && !activeActuator->IsOnceOnly())
			{
				trickwall->Close((nextActuator ? nextActuator : activeActuator)->GetDelay());
			}
		}
		if (activeActuator->GetActionType() == CActuator::Hold) trickwall->Open(0); // triggered by Gate
		if (activeActuator->GetActionType() == CActuator::Clear) {
			trickwall->Close(0);
			if (activeActuator->Action() == -1 && (nextActuator == NULL || nextActuator->Action() == -1) && !activeActuator->IsOnceOnly())
			{
				trickwall->Open((nextActuator ? nextActuator : activeActuator)->GetDelay());
			}
		}
		break;
	case FeldTyp::WALL:
		if (activeActuator->GetActionTarget() == CActuator::ActionTarget::Remote) {
			// switch 1: <actuator index="274" position="1">
			// switch 2: <actuator index="275" position="3">
			for (int dir = 0; dir < 4; dir++) {
				pTargetActuators = pTargetField->GetActuator(COMPASS_DIRECTION(dir));
				if (pTargetActuators.size() > 0) {
					CActuator* gateActuator = pTargetActuators.back();
					if (gateActuator->GetType() == CActuator::Gate) {
						if (activeActuator->GetActionType() == CActuator::Toggle) gateActuator->IncreaseGate();
						if (gateActuator->GateFull())
							InvokeRemoteWallActuator(gateActuator, NULL, events);
					}
					else {
						assert(false);
					}
				}
			}
		}
		else if (activeActuator->GetActionTarget() == CActuator::ActionTarget::Local) {
			for (int dir = 0; dir < 4; dir++) {
				pTargetActuators = pTargetField->GetActuator(COMPASS_DIRECTION(dir));
				if (pTargetActuators.size() > 0) {
					CActuator* gateActuator = pTargetActuators.back();
					if (gateActuator->GetType() == CActuator::Gate) {
						if (activeActuator->GetActionType() == CActuator::Set) gateActuator->DecreaseGate();
						if (gateActuator->GateFull())
							InvokeRemoteWallActuator(gateActuator, NULL, events);
					}
					else {
						// assert(false);
						// pTargetField->RotateActuators();
					}
				}
			}
		}
		break;

	default:
		break;
	}
}

void CGame::UseAlcove(CField* field, COMPASS_DIRECTION dir) {
	CGrpHeld* heroes = GetHeroes();
	CItem* itemInHand = heroes->GetItemInHand();
	SUBPOS_ABSOLUTE posAlcove = (SUBPOS_ABSOLUTE)dir;
	if (itemInHand == NULL) {
		if (field->GetItem(posAlcove).size() > 0) {
			heroes->TakeItemInHand(field->TakeItem(posAlcove));
		}
	}
	else {
		field->PutItem(itemInHand, posAlcove);
		heroes->EmptyHand();
	}
}

void CGame::PressDoorButton(CField* field) {
	CDoor* door = field->HoleDoor();
	if (door && door->hasButton()) {
		door->Toggle();
	}
}

int CGame::GetDataId(CItem* item) {
	if (item->getItemType() == CItem::ItemType::WeaponItem)
		return calcDataId(
			((CWeapon*)item)->GetSheetForGroup(),
			((CWeapon*)item)->GetOffsetForGroup(false));
	else if (item->getItemType() == CItem::ItemType::ClothItem)
		return calcDataId(
			((CCloth*)item)->GetSheetForGroup(),
			((CCloth*)item)->GetOffsetForGroup());
	else if (item->getItemType() == CItem::ItemType::MiscItem)
		return calcDataId(
			((CMiscellaneous*)item)->GetSheetForGroup(),
			((CMiscellaneous*)item)->GetOffsetForGroup());
	else if (item->getItemType() == CItem::ItemType::PotionItem)
		return calcDataId(
			((CPotion*)item)->GetSheetForGroup(),
			((CPotion*)item)->GetOffsetForGroup());
	else if (item->getItemType() == CItem::ItemType::ScrollItem)
		return calcDataId(
			((CScroll*)item)->GetSheetForGroup(),
			((CScroll*)item)->GetOffsetForGroup(false));
	else if (item->getItemType() == CItem::ItemType::ContainerItem)
		return calcDataId(
			((CContainer*)item)->GetSheetForGroup(),
			((CContainer*)item)->GetOffsetForGroup(false));
	else
		return -1;
}
int CGame::calcDataId(int sheet, int offset) {
	return sheet * 32 + offset;
}