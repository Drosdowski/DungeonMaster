#include "stdafx.h"
#include "Game.h"
#include "..\Feld.h"
#include "..\XMLParser\CDungeonMap.h"
#include "..\Mobs\Held.h"
#include "..\Mobs\MobGroups\GrpHeld.h"
#include "..\Items\Item.h"
#include "..\Items\CMiscellaneous.h"
#include "..\Items\Potion.h"
#include "..\Items\Container.h"

void CGame::ActivateHero(int heroId)
{
	GetHeroes()->Aktiviere(heroId);
}

void CGame::SwapHeroHand(int hand, int heroId)
{
	GetHeroes()->PutGetItem(hand, heroId);
}

void CGame::Sleep()
{
	GetHeroes()->SetzeModus(ASLEEP);
}

void CGame::Save()
{
	m_pMap->SaveGame(GetHeroes());
}

GameEvents CGame::UseItemOnMouth()
{
	GameEvents events;
	CGrpHeld* heroes = GetHeroes();
	CHeld* hero = heroes->GetActiveHero();
	CItem* item = heroes->GetItemInHand();
	if (!item) return events;

	if (item->getItemType() == CItem::ItemType::MiscItem) {
		CMiscellaneous* misc = (CMiscellaneous*)item;
		if (misc->GetGroup() == CMiscellaneous::ItemGroup::Consumable) {
			if (misc->GetType() == CMiscellaneousAttributes::MiscItemType::Water) {
				if (misc->GetSubtype() > 0) {
					hero->Trinken(50);
					misc->SetSubtype(misc->GetSubtype() - 1);
					AddSound(events, Sound::Swallowing, GetHeroes()->GetVector());
				}
			}
			else {
				hero->Essen(50);
				AddSound(events, Sound::Swallowing, GetHeroes()->GetVector());
				heroes->EmptyHand();
				delete item; // destroy permanently!
			}
		}
	}
	else if (item->getItemType() == CItem::ItemType::PotionItem) {
		CPotion* potion = (CPotion*)item;
		CPotionAttributes att = potion->GetAttributes();
		switch (potion->GetType())
		{
		case CPotionAttributes::Vi:
			hero->WerteTemporaerAendern(att.power * 10, 0, 0);
			att.power = 0;
			break;
		case CPotionAttributes::Ma:
			hero->WerteTemporaerAendern(0, att.power * 10, 0);
			att.power = 0;
			break;
		case CPotionAttributes::Water:
			hero->Trinken(50);
			break;
		default:
			break;
		}
		AddSound(events, Sound::Swallowing, GetHeroes()->GetVector());
		att.type = CPotionAttributes::PotionType::Empty;
		potion->MakePotion(att);
	}
	return events;
}

GameEvents CGame::UseFountain()
{
	GameEvents events;
	CHeld* hero = GetHeroes()->GetActiveHero();
	CItem* item = GetHeroes()->GetItemInHand();

	if (!item) {
		hero->Trinken(50); // todo amount drink?
		AddSound(events, Sound::Swallowing, GetHeroes()->GetVector());
	}
	else if (item->getItemType() == CItem::MiscItem) {
		CMiscellaneous* container = (CMiscellaneous*)item;
		if (container->GetIndex() == 11 && container->GetSubtype() < 3) {
			// Waterskin todo empty flask
			container->SetSubtype(3); // change to full
		}
	}
	else if (item->getItemType() == CItem::PotionItem) {
		CPotion* potion = (CPotion*)item;
		CPotionAttributes att = potion->GetAttributes();
		if (att.type == CPotionAttributes::Empty) {
			att.type = CPotionAttributes::Water;
			potion->MakePotion(att);
		}
	}
	return events;
}

void CGame::SwapBackpackSlot(int slot)
{
	CGrpHeld* heroes = GetHeroes();
	CHeld* hero = heroes->GetActiveHero();
	CItem* inHand = heroes->GetItemInHand();
	CItem* taken = NULL;

	if (inHand && inHand->CheckGroup(slot, inHand->GetGroup())) {
		taken = hero->SwitchItemAt(slot, inHand);
	}
	else if (!inHand) {
		taken = hero->GetItemCarrying(slot);
	}
	else {
		return; // Item passt nicht in diesen Slot
	}
	heroes->EmptyHand();
	if (taken) {
		heroes->TakeItemInHand(taken);
		if (!inHand)
			hero->RemoveItemCarrying(slot);
	}
}

void CGame::SwapContainerSlot(int slot)
{
	CGrpHeld* heroes = GetHeroes();
	CItem* actionItem = heroes->GetActiveHero()->GetItemCarrying(1);
	if (!actionItem || actionItem->getItemType() != CItem::ContainerItem) return;

	CContainer* container = (CContainer*)actionItem;
	CItem* inHand = heroes->GetItemInHand();
	CItem* taken = inHand ? container->SwitchItemAt(slot, inHand) : container->GetItemCarrying(slot);
	heroes->EmptyHand();
	if (taken) {
		heroes->TakeItemInHand(taken);
		if (!inHand)
			container->RemoveItemCarrying(slot);
	}
}
