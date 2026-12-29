#pragma once
class CMonsterConst
{
public:
	int size;
	bool side_attack;
	bool attack_anyone;
	bool levitate;
	int sight_range = 6; // Felder, nur in Blickrichtung
	int smell_range = 1; // Felder, rundum; 0 = folgt keiner Spur
	bool non_material;
	int height;
	bool mirror_front;
	int mirror_front_dist;
	int move_dur; // 1/6 Sekunde je Tick
	int attack_dur;
	int armor;
	int attack_power;
	int poison;
	int defense;
	int spell_casting_range;
	int fire_res;
	int poison_res;
};

