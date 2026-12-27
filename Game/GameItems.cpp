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

void CGame::PrepareMoveObjects(VEKTOR heroPos) {
	CField* field = m_pMap->GetField(heroPos);
	// Flag setzen, Item muss sich ggf. noch bewegen
	for (int s = 0; s < 4; s++) {
		SUBPOS_ABSOLUTE posAbs = (SUBPOS_ABSOLUTE)s;
		std::deque<CItem*> pile = field->GetItem(posAbs);
		if (!pile.empty()) {
			for (CItem* item : pile)
				item->ResethasMoved();
		}
		std::deque<CMagicMissile*> magicMissiles = field->GetMagicMissile(posAbs);
		if (!magicMissiles.empty()) {
			for (CMagicMissile* magicMissile : magicMissiles)
				magicMissile->ResethasMoved();
		}
	}
}

void CGame::CheckFlyingItemCollisions(VEKTOR heroPos) {
	CField* field = m_pMap->GetField(heroPos);
	for (int s = 0; s < 4; s++) {
		SUBPOS_ABSOLUTE posAbs = (SUBPOS_ABSOLUTE)s;
		std::deque<CItem*> items = field->GetItem(posAbs);
		if (!items.empty()) {
			CItem* topItem = items.back(); // todo prüfen, reicht es, nur das oberste anzuschauen, gibt es > 1 fliegende Items je Feld
			if (topItem->IsFlying()) {

				CGrpMonster* pGroupMonster = field->GetMonsterGroup();
				if (pGroupMonster) {
					CMonster* pHittedMonster = pGroupMonster->GetMonsterByAbsSubPos(posAbs);
					if (pHittedMonster) {
						CMonsterConst mc = m_pMonsterInfos->GetMonsterInfo(pGroupMonster->GetType());
						if (!mc.non_material)
						{
							pGroupMonster->DoDamage((rand() % 6 + 1), 0, heroPos, true);
							topItem->Stop();
						}
					}
					else {
						// todo kann auch spieler treffen!
					}
				}
			}
		}
	}
}

void CGame::MoveItems(VEKTOR itemPos, GameEvents& events) {
	CField* field = m_pMap->GetField(itemPos);

	for (int s = 0; s < 4; s++) {
		SUBPOS_ABSOLUTE posAbs = (SUBPOS_ABSOLUTE)s;
		std::deque<CItem*> pile = field->GetItem(posAbs);
		if (!pile.empty()) {
			for (CItem* pItem : pile) {
				if (pItem->IsFlying() && !pItem->HasMovedThisTick()) {
					// fliegendes Item gefunden
					SUBPOS_ABSOLUTE newPos = CHelpfulValues::FindNextSubposWithoutFieldChange(posAbs, pItem->m_flyForce);

					if (newPos == OUTSIDE) {
						// Feld verlassen
						CField* newField = m_pMap->GetField(itemPos.x + sign(pItem->m_flyForce.x), itemPos.y + sign(pItem->m_flyForce.y), itemPos.z);
						if (!newField->BlockedToWalk()) {
							pItem = field->TakeItem(posAbs);
							COMPASS_DIRECTION direction = pItem->GetDirection();
							newField = ChangeFieldWithTeleporter(newField, posAbs, direction);
							pItem->SetDirection(direction);
							newField = ChangeFieldWithStairs(newField, pItem, posAbs);
							// westlich von west ist ost => anders rum subpos suchen
							if (pItem->IsFlying()) // todo unnötioge frage?
								newPos = CHelpfulValues::FindNextSubposWithoutFieldChange(posAbs, VEKTOR{ -pItem->m_flyForce.x, -pItem->m_flyForce.y, 0 });
							else
								newPos = posAbs;
							pItem->SetDone(); // im neuen Feld nicht noch einmal bewegen
							newField->PutItem(pItem, newPos);
						}
						else {
							// nicht bewegen, sondern stehen bleiben (unten)
							pItem->m_flyForce = { 0,0,0 };
							if (pItem->getItemType() == CItem::ItemType::PotionItem)
							{
								CPotion* pPotion = (CPotion*)pItem;
								CPotionAttributes::PotionType potionType = pPotion->GetType();
								CMagicMissile::MagicMissileType missileType = CMagicMissile::None;
								if (potionType == CPotionAttributes::PotionType::Ful) {
									missileType = CMagicMissile::MagicMissileType::Fireball;
								}
								else if (potionType == CPotionAttributes::PotionType::Ven) {
									missileType = CMagicMissile::MagicMissileType::Poison;
								}
								if (missileType != CMagicMissile::None) {
									pItem = field->TakeItem(posAbs);
									CMagicMissile* pMissile = NULL;
									pMissile = new CMagicMissile(missileType, pPotion->GetAttributes().power, pItem->m_flyForce);
									pMissile->Explode();
									field->CastMissile(pMissile, posAbs);

									if (pMissile->GetType() == CMagicMissile::Fireball || pMissile->GetType() == CMagicMissile::Lightning)
									{
										CGrpHeld* pGrpHeld = m_pMap->GetHeroes();
										CGrpMonster* pGroupMonster = field->GetMonsterGroup();
										AddSound(events, Sound::ExplodingFireball, itemPos);
										if (CHelpfulValues::VectorEqual(itemPos, pGrpHeld->GetVector())) {
											pGrpHeld->DoDamage(pMissile->GetStrength() * 10, 0, itemPos, true);
										}
										else if (pGroupMonster) {
											pGroupMonster->DoDamage(pMissile->GetStrength() * (rand() % 6 + 1), 0, itemPos, true);
										}
									}
									else {
										AddSound(events, Sound::ExplodingSpell, itemPos);
									}
									delete pItem;
								}
							}

						}
					}
					else {
						pItem = field->TakeItem(posAbs);
						pItem->ReduceSpeed();
						field->PutItem(pItem, newPos);
					}
				}
				if (!pItem->IsFlying()) {
					CPit* pit = field->HolePit();
					if (pit) {
						if (pit->GetState() == CPit::Opened) {
							pItem = field->TakeItem(posAbs);
							itemPos = MoveDown(itemPos);
							CField* newField = m_pMap->GetField(itemPos);
							newField->PutItem(pItem, posAbs);
						}
					}
				}
			}

		}
	}
}
