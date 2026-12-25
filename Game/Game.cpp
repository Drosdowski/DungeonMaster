#include "stdafx.h"
#include "Game.h"
#include "..\Feld.h"
#include "..\XMLParser\CDungeonMap.h"
#include "..\Mobs\MobGroups\GrpHeld.h"
#include "..\Mobs\Held.h"
#include "..\Items\Item.h"
#include "..\CalculationHelper\CHelpfulValues.h"

TickEvents CGame::Tick(bool executeMove)
{
	TickEvents events;
	CGrpHeld* heroes = m_world.GetHeroes();
	// Feld vor allen Bewegungen merken: hier landet das Inventar Gefallener
	CField* field = m_world.GetMap()->GetField(heroes->GetVector());

	if (heroes->AsleepAndAttacked()) {
		heroes->SetzeModus(DEFAULT);
		events.wokeUp = true;
	}
	events.championHurt = heroes->Altern();

	DropInventoryOfDeadHeroes(heroes, field);

	if (heroes->GetNumberOfHeroes() > 0) {
		m_world.MoveAnythingNearby();
		m_world.TriggerActuatorsNearby();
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

void CGame::Walk(TickEvents& events)
{
	VEKTOR posTarget, posFrom, posFinal;
	CGrpHeld* pGrpHeroes = m_world.GetHeroes();
	boolean collision = false;
	posFrom = pGrpHeroes->GetVector();
	bool bLaufbereit = m_world.GetHeroes()->Laufbereit();

	switch (m_requestedMove)
	{
	case LINKS_DREHEN:
	case RECHTS_DREHEN:
		if (bLaufbereit)
		{
			m_world.TriggerMoveAnimation();
			if (m_world.OnStairs()) {
				// auf Treppe drehen = Treppe nutzen!
				posFinal = m_world.GrpHeroWalkTo(posFrom, collision);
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
			if (m_world.OnStairs() && m_requestedMove == RUECKWAERTS) {
				// Sonderregel: Treppe rückwärts läuft nicht gegen die Wand hinter der Gruppe, sondern rauf/runter
				posFinal = m_world.GrpHeroWalkTo(posFrom, collision);
				m_world.TriggerMoveAnimation();
				pGrpHeroes->Laufen(posFinal, false);
			}
			else {
				posTarget = CHelpfulValues::GetNextFieldKoord(m_requestedMove, pGrpHeroes->GetDirection(), 1, pGrpHeroes->GetVector());
				posFinal = m_world.GrpHeroWalkTo(posTarget, collision);
				if (collision)
				{
					pGrpHeroes->Kollision(m_requestedMove);
					events.hitWall = true;
				}
				else if (posFinal.x != posFrom.x || posFinal.y != posFrom.y || posFinal.z != posFrom.z)
				{
					m_world.TriggerMoveAnimation();
					pGrpHeroes->Laufen(posFinal, false);
				}
			}
		}
		break;
	}
	m_requestedMove = NIX;
}
