#include "stdafx.h"
#include "Game.h"
#include "..\XMLParser\ItemInfos.h"
#include "..\XMLParser\AttackInfos.h"
#include "..\XMLParser\MonsterInfos.h"
#include "..\Feld.h"
#include "..\XMLParser\CDungeonMap.h"
#include "..\Mobs\MobGroups\GrpHeld.h"
#include "..\Mobs\Held.h"
#include "..\Items\Item.h"
#include "..\CalculationHelper\CHelpfulValues.h"

CGame::CGame() = default;
CGame::~CGame() = default;

void CGame::Load()
{
	m_pItemInfos = std::make_unique<CItemInfos>();
	m_pAttackInfos = std::make_unique<CAttackInfos>();
	m_pMonsterInfos = std::make_unique<CMonsterInfos>();
	m_pMap = std::make_unique<CDungeonMap>(m_pItemInfos.get(), m_pMonsterInfos.get());
	m_scent.clear(); // Zeiger auf Felder der alten Karte
}

CGrpHeld* CGame::GetHeroes()
{
	return m_pMap ? m_pMap->GetHeroes() : NULL;
}

void CGame::AddSound(GameEvents& events, Sound sound, VEKTOR source)
{
	VEKTOR hero = GetHeroes()->GetVector();
	if (source.z != hero.z) return; // andere Ebene

	int distance = abs(source.x - hero.x) + abs(source.y - hero.y);
	TRACE("Sound %d aus Feld %d,%d Entfernung %d\n", (int)sound, source.x, source.y, distance);
	if (distance > HEARING_RANGE) return;

	int volume = distance <= 1 ? 1000 : 1000 * (HEARING_RANGE + 1 - distance) / HEARING_RANGE;
	events.sounds.push_back({ sound, volume });
}

GameEvents CGame::Tick(bool executeMove)
{
	GameEvents events;
	CGrpHeld* heroes = GetHeroes();
	// Feld vor allen Bewegungen merken: hier landet das Inventar Gefallener
	CField* field = GetMap()->GetField(heroes->GetVector());

	if (heroes->AsleepAndAttacked()) {
		heroes->SetzeModus(DEFAULT);
		events.wokeUp = true;
	}
	events.championHurt = heroes->Altern();

	DropInventoryOfDeadHeroes(heroes, field);

	m_tick++;
	if (m_tick % TORCH_BURN_TICKS == 0) heroes->BurnTorches();
	heroes->FadeMagicLight();
	if (heroes->GetNumberOfHeroes() > 0) {
		m_scent[field] = m_tick;
		MoveAnythingNearby(events);
		TriggerActuatorsNearby(events);
	}

	if (executeMove) {
		Walk(events);
	}
	return events;
}

void CGame::DropInventoryOfDeadHeroes(CGrpHeld* heroes, CField* field)
{
	for (int i = 1; i < 5; i++) {
		CHeld* hero = heroes->GetHero(i);
		if (hero && !hero->isAlive() && hero->GetItemCarrying(30)) {
			for (int id = 0; id < 31; id++) {
				CItem* item = hero->GetItemCarrying(id);
				if (item) {
					hero->RemoveItemCarrying(id);
					field->PutItem(item, hero->HoleSubPosition());
				}
			}
		}
	}
}

void CGame::Walk(GameEvents& events)
{
	VEKTOR posTarget, posFrom, posFinal;
	CGrpHeld* pGrpHeroes = GetHeroes();
	boolean collision = false;
	posFrom = pGrpHeroes->GetVector();
	bool bLaufbereit = GetHeroes()->Laufbereit();

	switch (m_requestedMove)
	{
	case LINKS_DREHEN:
	case RECHTS_DREHEN:
		if (bLaufbereit)
		{
			events.moved = true;
			if (OnStairs()) {
				// auf Treppe drehen = Treppe nutzen!
				posFinal = GrpHeroWalkTo(posFrom, collision);
				pGrpHeroes->Laufen(posFinal, false);
			}
			else {
				if (m_requestedMove == LINKS_DREHEN)
					pGrpHeroes->DrehenRelativ(LINKS);
				else
					pGrpHeroes->DrehenRelativ(RECHTS);
				pGrpHeroes->ChangeCompass();
			}
		}
		break;
	case LINKS_STRAFE:
	case RUECKWAERTS:
	case RECHTS_STRAFE:
	case VORWAERTS:
		if (bLaufbereit)
		{
			if (OnStairs() && m_requestedMove == RUECKWAERTS) {
				// Sonderregel: Treppe rückwärts läuft nicht gegen die Wand hinter der Gruppe, sondern rauf/runter
				posFinal = GrpHeroWalkTo(posFrom, collision);
				events.moved = true;
				pGrpHeroes->Laufen(posFinal, false);
			}
			else {
				posTarget = CHelpfulValues::GetNextFieldKoord(m_requestedMove, pGrpHeroes->GetDirection(), 1, pGrpHeroes->GetVector());
				posFinal = GrpHeroWalkTo(posTarget, collision);
				if (collision)
				{
					pGrpHeroes->Kollision(m_requestedMove);
					events.hitWall = true;
				}
				else if (posFinal.x != posFrom.x || posFinal.y != posFrom.y || posFinal.z != posFrom.z)
				{
					events.moved = true;
					pGrpHeroes->Laufen(posFinal, false);
				}
			}
		}
		break;
	}
	m_requestedMove = NIX;
}
