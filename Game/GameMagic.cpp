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
#include "..\Items\MagicMissile.h"
#include "..\CalculationHelper\CHelpfulValues.h"

static void CastPotion(CPotion* potion, int power, CPotionAttributes::PotionType type) {
	CPotionAttributes attribute;
	attribute.power = power;
	attribute.type = type;
	potion->MakePotion(attribute);
}

static void CastMagicMissile(CGrpHeld* grpHelden, CDungeonMap* map, CMagicMissile::MagicMissileType missileType, int size) {
	COMPASS_DIRECTION grpDir = grpHelden->GetDirection();
	SUBPOS_ABSOLUTE absPos = grpHelden->GetHero(grpHelden->GetActiveWizard())->HoleSubPosition();
	SUBPOS relPos = CHelpfulValues::GetRelativeSubPosPassive(absPos, grpDir);
	VEKTOR pos = grpHelden->GetVector();
	CMagicMissile* magicMissile = new CMagicMissile(missileType, size, pos);
	SUBPOS_ABSOLUTE itemRegionReal = CHelpfulValues::GetRelativeSubPosActive(relPos, grpDir);
	VEKTOR force = CHelpfulValues::MakeVektor(grpDir, size * 4);
	magicMissile->m_flyForce = force;

	map->GetField(pos)->CastMissile(magicMissile, itemRegionReal);
	// todo: EXP =rand(7)+((spell difficulty+spell power)*16)+(8*((spell power - 1)*spell difficulty))+((spell difficulty+spell power)*(spell difficulty + spell power))
}

void CGame::CastSpell()
{
	CGrpHeld* grpHelden = GetHeroes();
	CHeld* pHeld = grpHelden->GetHero(grpHelden->GetActiveWizard());
	if (!pHeld || !pHeld->isAlive()) return;

	int* spell = pHeld->getSpell();

	CItem* itemInLeftHand = pHeld->GetItemCarrying(0);
	CItem* itemInRightHand = pHeld->GetItemCarrying(1);
	bool emptyFlaskInLeftHand = itemInLeftHand && itemInLeftHand->getItemType() == CItem::PotionItem && ((CPotion*)itemInLeftHand)->GetType() == CPotionAttributes::PotionType::Empty;
	bool emptyFlaskInRightHand = itemInRightHand && itemInRightHand->getItemType() == CItem::PotionItem && ((CPotion*)itemInRightHand)->GetType() == CPotionAttributes::PotionType::Empty;

	// Magic Missiles
	if (spell[2] == 4 && spell[3] == 4 && spell[4] <= 0) {
		CastMagicMissile(grpHelden, GetMap(), CMagicMissile::MagicMissileType::Fireball, spell[1]);
	}
	else if (spell[2] == 5 && spell[3] == 1 && spell[4] <= 0) {
		CastMagicMissile(grpHelden, GetMap(), CMagicMissile::MagicMissileType::Poison, spell[1]);
	}
	else if (spell[2] == 3 && spell[3] == 3 && spell[4] == 5) {
		CastMagicMissile(grpHelden, GetMap(), CMagicMissile::MagicMissileType::Lightning, spell[1]);
	}
	else if (spell[2] == 6 && spell[3] <= 0) {
		CastMagicMissile(grpHelden, GetMap(), CMagicMissile::MagicMissileType::OpenDoor, spell[1]);
	}
	else if (spell[2] == 5 && spell[3] == 2 && spell[4] <= 0) {
		CastMagicMissile(grpHelden, GetMap(), CMagicMissile::MagicMissileType::AntiMagic, spell[1]);
	}
	// Potions
	else if (spell[2] == 1 || spell[2] == 2)
	{
		CPotionAttributes::PotionType potionTyp = ((spell[2] == 1) ? CPotionAttributes::Ma : CPotionAttributes::Vi);
		if (emptyFlaskInRightHand) {
			CastPotion((CPotion*)itemInRightHand, spell[1], potionTyp);
		}
		else if (emptyFlaskInLeftHand) {
			CastPotion((CPotion*)itemInLeftHand, spell[1], potionTyp);
		}
	}
	pHeld->resetRuneTable();
}

void CGame::UndoRune()
{
	CHeld* caster = GetHeroes()->GetHero(GetHeroes()->GetActiveWizard());
	if (caster && caster->isAlive()) {
		caster->undoRune();
	}
}

void CGame::AddRune(int runeId)
{
	CHeld* caster = GetHeroes()->GetHero(GetHeroes()->GetActiveWizard());
	if (!caster) return;

	int manaNeeded = CHelpfulValues::ManaCost(caster->getRuneTableId(), runeId, caster->GetPower());
	if (caster->UseMana(manaNeeded)) {
		caster->storeRune(runeId);
	}
}

bool CGame::SelectCaster(int heroId)
{
	return GetHeroes()->SetActiveCaster(heroId) != 0;
}

void CGame::ChooseHeroForAction(int heroId)
{
	GetHeroes()->ChooseHeroForAction(heroId);
}

void CGame::PassAction()
{
	GetHeroes()->PassAction();
}

void CGame::RecruitHero(int number)
{
	GetHeroes()->InitHeld(number);
}

bool CGame::ToggleBackpack()
{
	CGrpHeld* heroes = GetHeroes();
	if (heroes->GetModus() == DEFAULT) {
		heroes->SetzeModus(BACKPACK);
	}
	else if (heroes->GetModus() == BACKPACK) {
		heroes->SetzeModus(DEFAULT);
		return true;
	}
	return false;
}

void CGame::WakeUp()
{
	GetHeroes()->SetzeModus(DEFAULT);
}
