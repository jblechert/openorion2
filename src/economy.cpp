/*
 * This file is part of OpenOrion2
 * Copyright (C) 2023 Martin Doucha
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */


#include <cstring>
#include <cstdlib>
#include <cmath>
#include <stdexcept>
#include "utils.h"
#include "tech.h"
#include "gamestate.h"

#define TRADE_GOODS_COST 0
#define FREIGHTER_FLEET_SIZE 5
#define FREIGHTER_COST 50
#define SPY_COST 100
#define COLONY_SHIP_COST 500
#define SUPPORT_SHIP_COST 100
#define TERRAFORM_STEP_COST 250
#define STARVATION_LOSS 50
#define POPULATION_UNIT 1000
#define MORALE_STEP 5	// percent per morale point
#define SOLDIER_TRAINING_TURNS 5
#define COMMAND_POINT_COST 10

struct BuildingInfo {
	uint8_t tech;
	uint16_t cost;
	uint8_t maintenance;
};

// Indexed by building ID
static const BuildingInfo buildingInfo[MAX_BUILDINGS] = {
	{0, 0, 0},
	{TECH_ALIEN_MANAGEMENT_CENTER, 60, 1},
	{TECH_ARMOR_BARRACKS, 150, 2},
	{15, 1000, 5},	// Artemis System Net
	{18, 200, 4},	// Astro University
	{19, 150, 3},	// Atmospheric Renewer
	{21, 200, 3},	// Autolab
	{TECH_AUTOMATED_FACTORIES, 60, 1},
	{27, 1000, 3},	// Battlestation
	{32, 200, 0},	// Capitol
	{39, 100, 2},	// Cloning Center
	{TECH_COLONY_BASE, 200, 0},
	{49, 250, 3},	// Deep Core Mine
	{50, 200, 8},	// Core Waste Dump
	{52, 500, 2},	// Dimensional Portal
	{61, 60, 1},	// Biospheres
	{68, 200, 10},	// Food Replicators
	{74, 500, 0},	// Gaia Transformation
	{75, 250, 3},	// Galactic Currency Exchange
	{76, 250, 3},	// Galactic Cybernet
	{86, 120, 1},	// Holo Simulator
	{TECH_HYDROPONIC_FARM, 60, 2},
	{TECH_MARINE_BARRACKS, 60, 1},
	{129, 500, 5},	// Barrier Shield
	{130, 200, 3},	// Flux Shield
	{131, 120, 2},	// Gravity Generator
	{132, 120, 2},	// Missile Base
	{133, 200, 2},	// Ground Batteries
	{134, 80, 1},	// Radiation Shield
	{135, 150, 2},	// Stock Exchange
	{136, 150, 2},	// Supercomputer
	{141, 250, 3},	// Pleasure Dome
	{142, 80, 1},	// Pollution Processor
	{152, 200, 3},	// Recyclotron
	{154, 200, 3},	// Robotic Factory
	{TECH_RESEARCH_LABORATORY, 60, 1},
	{156, 150, 2},	// Robo-Miner Plant
	{162, 120, 0},	// Soil Enrichment
	{TECH_SPACE_ACADEMY, 100, 2},
	{164, 80, 1},	// Spaceport
	{TECH_STAR_BASE, 400, 2},
	{169, 2500, 4},	// Star Fortress
	{174, 1000, 6},	// Stellar Converter
	{178, 150, 4},	// Subterranean Farms
	{TECH_TERRAFORMING, 250, 0},
	{197, 300, 3},	// Warp Interdictor
	{198, 200, 3},	// Weather Controller
	{67, 150, 2},	// Fighter Garrison
	{16, 800, 0}	// Artificial Planet
};

// Automatic construction priorities
static const uint8_t autobuildList[] = {
	BUILDING_MARINE_BARRACKS, BUILDING_AUTOMATED_FACTORY,
	BUILDING_RESEARCH_LAB, BUILDING_HYDROPONIC_FARM, BUILDING_BIOSPHERES,
	BUILDING_SOIL_ENRICHMENT, BUILDING_ROBO_MINER_PLANT,
	BUILDING_CLONING_CENTER, BUILDING_SPACEPORT, BUILDING_SUPERCOMPUTER,
	BUILDING_POLLUTION_PROCESSOR, BUILDING_STOCK_EXCHANGE,
	BUILDING_HOLO_SIMULATOR, BUILDING_ROBOTIC_FACTORY,
	BUILDING_ASTRO_UNIVERSITY, BUILDING_GRAVITY_GENERATOR,
	BUILDING_ATMOSPHERE_RENEWER, BUILDING_AUTOLAB,
	BUILDING_DEEP_CORE_MINE, BUILDING_GALACTIC_CYBERNET,
	BUILDING_PLEASURE_DOME, BUILDING_SUBTERRANEAN_FARMS,
	BUILDING_WEATHER_CONTROLLER, BUILDING_STAR_BASE, 0
};

// Base food production per farmer
static const uint8_t climateFood[PLANET_CLIMATE_COUNT] = {
	0, 0, 0, 1, 1, 2, 2, 1, 2, 3
};

// Extra building maintenance in percent
static const uint8_t climateMaintenance[PLANET_CLIMATE_COUNT] = {
	50, 25, 0, 25, 0, 0, 0, 0, 0, 0
};

static const uint8_t roboticFactoryOutput[] = {5, 8, 10, 15, 20};

// Output bonus of computer players by difficulty in quarters per colonist
static const int aiOutputBonus[DIFFICULTY_COUNT] = {-2, 0, 2, 4, 8};
static const int aiMoneyBonus[DIFFICULTY_COUNT] = {0, 0, 25, 50, 75};

// Extra food per farmer in half-units. Aquatic races see ocean and terran
// planets as gaia and tundra as swamp.
static const int aquaticFoodBonus[PLANET_CLIMATE_COUNT] = {
	0, 0, 0, 0, 2, 2, 0, 0, 2, 0
};

// Percent bonuses indexed by government type
static const int8_t governmentMoney[] = {0, 0, 0, 0, 50, 75, 0, 0};
static const int8_t governmentScience[] = {-50, -50, 0, 0, 50, 75, 0, 0};
static const int8_t governmentIndustry[] = {0, 0, 0, 0, 0, 0, 50, 100};
static const int8_t capitolMorale[] = {-10, -10, -7, -7, -4, -7, 0, 0};

// Calculate percentage bonus or penalty. Halves are rounded towards zero.
static int percentBonus(int value, int percent) {
	int tmp = value * percent;

	return tmp < 0 ? -((49 - tmp) / 100) : (tmp + 49) / 100;
}

static int isUnification(const Player *pptr) {
	return pptr->traits[TRAIT_GOVERNMENT] >= GOVERNMENT_UNIFICATION;
}

unsigned Colony::countJob(unsigned job) const {
	unsigned i, ret = 0;

	for (i = 0; i < population; i++) {
		ret += colonists[i].job == job;
	}

	return ret;
}

int Colony::isActive(void) const {
	return planet >= 0 && owner < MAX_PLAYERS;
}

int Colony::queuePosition(int item) const {
	int i;

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		if (build_queue[i] == item) {
			return i;
		}
	}

	return -1;
}

// Assign requested number of colonists to each job. Colonists change their
// job only if necessary.
void Colony::assignJobs(unsigned farmers, unsigned workers) {
	unsigned i, limits[3], counts[3] = {0};

	if (farmers + workers > population) {
		throw std::invalid_argument("Not enough colonists");
	}

	limits[FARMER] = farmers;
	limits[WORKER] = workers;
	limits[SCIENTIST] = population - farmers - workers;

	for (i = 0; i < population; i++) {
		if (counts[colonists[i].job] < limits[colonists[i].job]) {
			counts[colonists[i].job]++;
		} else {
			colonists[i].job = SCIENTIST + 1;
		}
	}

	for (i = 0; i < population; i++) {
		unsigned job;

		if (colonists[i].job <= SCIENTIST) {
			continue;
		}

		for (job = FARMER; counts[job] >= limits[job]; job++);

		colonists[i].job = job;
		counts[job]++;
	}
}

unsigned buildingMaintenance(unsigned building) {
	return building < MAX_BUILDINGS ? buildingInfo[building].maintenance :
		0;
}

int GameState::colonyMorale(unsigned colony_id) const {
	const Colony *cptr = _colonies + colony_id;
	const Player *pptr = _players + cptr->owner;
	unsigned i, gov = pptr->traits[TRAIT_GOVERNMENT];
	int ret = 0;

	// Unification governments ignore morale completely
	if (isUnification(pptr)) {
		return 0;
	}

	if (gov <= GOVERNMENT_IMPERIUM &&
		!cptr->buildings[BUILDING_MARINE_BARRACKS] &&
		!cptr->buildings[BUILDING_ARMOR_BARRACKS]) {
		ret -= 4;
	}

	if (gov == GOVERNMENT_IMPERIUM) {
		ret += 4;
	}

	for (i = 0; i < _colonyCount; i++) {
		if (_colonies[i].isActive() &&
			_colonies[i].owner == cptr->owner &&
			_colonies[i].buildings[BUILDING_CAPITOL]) {
			break;
		}
	}

	if (i >= _colonyCount) {
		ret += capitolMorale[gov];
	}

	ret += cptr->buildings[BUILDING_HOLO_SIMULATOR] ? 4 : 0;
	ret += cptr->buildings[BUILDING_PLEASURE_DOME] ? 6 : 0;
	ret += pptr->knowsTechnology(TECH_VIRTUAL_REALITY_NETWORK) ? 4 : 0;

	if (gov <= GOVERNMENT_IMPERIUM &&
		pptr->knowsTechnology(TECH_PSIONICS)) {
		ret += 2;
	}

	return ret;
}

// Apply percent modifier and the output bonus of computer players. The bonus is
// given in quarters per colonist.
static int adjustOutput(int value, int percent, int ai_bonus) {
	if (!ai_bonus && percent > -100) {
		return value + percentBonus(value, percent);
	}

	value = value * (100 + percent) + 25 * ai_bonus;
	return value > 0 ? (value + 50) / 100 : 0;
}

// Update everything that depends only on the colony itself
void GameState::updateColony(unsigned colony_id) {
	Colony *cptr = _colonies + colony_id;
	const Planet *planet = _planets + cptr->planet;
	const Player *pptr = _players + cptr->owner;
	const uint8_t *bld = cptr->buildings;
	unsigned i, gov = pptr->traits[TRAIT_GOVERNMENT];
	unsigned counts[3] = {0};
	int isAI = pptr->objective != OBJECTIVE_HUMAN;
	int percent, food = 0, industry = 0, research = 0, money, flat;
	int bonus, pollution, consumption, cyborgs = 0, eaters = 0;

	if (cptr->is_outpost) {
		cptr->morale = 0;
		cptr->total_food = cptr->net_industry = 0;
		cptr->total_research = cptr->total_revenue = 0;
		cptr->food_consumption = cptr->industry_consumption = 0;
		cptr->pollution = cptr->tax_revenue = 0;
		cptr->upkeep = 0;
		cptr->budget_deficit = 0;
		return;
	}

	cptr->climate = planet->climate;

	if (planet->climate == RADIATED && (bld[BUILDING_RADIATION_SHIELD] ||
		bld[BUILDING_FLUX_SHIELD] || bld[BUILDING_BARRIER_SHIELD])) {
		cptr->climate = BARREN;
	}

	cptr->morale = colonyMorale(colony_id);
	percent = cptr->morale * MORALE_STEP;

	// Production per colonist, racial bonuses not included
	cptr->food_per_farmer = 2 * planet->foodbase;

	if (cptr->food_per_farmer) {
		cptr->food_per_farmer += bld[BUILDING_WEATHER_CONTROLLER] ? 4 :
			0;
		cptr->food_per_farmer += bld[BUILDING_ASTRO_UNIVERSITY] ? 2 : 0;
		cptr->food_per_farmer +=
			pptr->knowsTechnology(TECH_BIOMORPHIC_FUNGI) ? 2 : 0;
	}

	cptr->industry_per_worker = planet->baseProduction();
	cptr->industry_per_worker += bld[BUILDING_AUTOMATED_FACTORY] ? 1 : 0;
	cptr->industry_per_worker += bld[BUILDING_ROBO_MINER_PLANT] ? 2 : 0;
	cptr->industry_per_worker += bld[BUILDING_DEEP_CORE_MINE] ? 3 : 0;
	cptr->industry_per_worker += bld[BUILDING_ASTRO_UNIVERSITY] ? 1 : 0;
	cptr->industry_per_worker +=
		pptr->knowsTechnology(TECH_MICROLITE_CONSTRUCTION) ? 1 : 0;

	cptr->research_per_scientist = 3;
	cptr->research_per_scientist += bld[BUILDING_RESEARCH_LAB] ? 1 : 0;
	cptr->research_per_scientist += bld[BUILDING_SUPERCOMPUTER] ? 2 : 0;
	cptr->research_per_scientist += bld[BUILDING_GALACTIC_CYBERNET] ? 3 : 0;
	cptr->research_per_scientist += bld[BUILDING_ASTRO_UNIVERSITY] ? 1 : 0;
	cptr->research_per_scientist +=
		pptr->knowsTechnology(TECH_HEIGHTENED_INTELLIGENCE) ? 1 : 0;

	if (planet->special == ANCIENT_ARTIFACTS) {
		cptr->research_per_scientist += 2;
	} else if (planet->special == ORION_SPECIAL) {
		cptr->research_per_scientist += 5;
	}

	for (i = 0; i < cptr->population; i++) {
		const Colonist *col = cptr->colonists + i;
		const Player *race = col->race < _playerCount ?
			_players + col->race : NULL;

		counts[col->job]++;

		if (col->race == ANDROID) {
			cyborgs += 2;
		} else if (race && race->traits[TRAIT_CYBERNETIC]) {
			cyborgs++;
			eaters++;
		} else if (!race || !race->traits[TRAIT_LITHOVORE]) {
			eaters += 2;
		}

		switch (col->job) {
		case FARMER:
			food += cptr->food_per_farmer;
			food += race ? race->traits[TRAIT_FARMING] : 0;
			food += race && race->traits[TRAIT_AQUATIC] ?
				aquaticFoodBonus[cptr->climate] : 0;
			food += col->race == NATIVE ? 4 : 0;
			food += col->race == ANDROID ? 6 : 0;
			break;

		case WORKER:
			industry += cptr->industry_per_worker;
			industry += race ? race->traits[TRAIT_INDUSTRY] : 0;
			industry += col->race == ANDROID ? 3 : 0;
			break;

		case SCIENTIST:
			research += cptr->research_per_scientist;
			research += race ? race->traits[TRAIT_SCIENCE] : 0;
			research += col->race == ANDROID ? 3 : 0;
			break;
		}
	}

	cptr->food_consumption = (eaters + 1) / 2;
	cptr->industry_consumption = (cyborgs + 1) / 2;
	money = cptr->population;
	money += percentBonus(money * pptr->traits[TRAIT_MONEY], 50);
	money += isAI ? (cptr->population *
		aiMoneyBonus[_settings.difficulty] + 50) / 100 : 0;
	money += percentBonus(money, percent + governmentMoney[gov] +
		(bld[BUILDING_SPACEPORT] ? 50 : 0) +
		(bld[BUILDING_STOCK_EXCHANGE] ? 100 : 0) +
		(pptr->knowsTechnology(TECH_GALACTIC_CURRENCY_EXCHANGE) ? 50 :
		0));

	if (planet->special == GOLD_DEPOSITS) {
		money += 5;
	} else if (planet->special == GEM_DEPOSITS) {
		money += 10;
	}

	if (!bld[BUILDING_GRAVITY_GENERATOR]) {
		percent += pptr->gravityPenalty(planet->gravity);
	}

	bonus = isAI ? aiOutputBonus[_settings.difficulty] : 0;
	food = adjustOutput(food, percent + governmentIndustry[gov],
		bonus * counts[FARMER]);
	industry = adjustOutput(industry, percent + governmentIndustry[gov],
		bonus * counts[WORKER]);
	research = adjustOutput(research, percent + governmentScience[gov],
		bonus * counts[SCIENTIST]);

	cptr->total_food = (food + 1) / 2;
	cptr->total_food += bld[BUILDING_HYDROPONIC_FARM] ? 2 : 0;
	cptr->total_food += bld[BUILDING_SUBTERRANEAN_FARMS] ? 4 : 0;

	research += bld[BUILDING_RESEARCH_LAB] ? 5 : 0;
	research += bld[BUILDING_SUPERCOMPUTER] ? 10 : 0;
	research += bld[BUILDING_GALACTIC_CYBERNET] ? 15 : 0;
	research += bld[BUILDING_AUTOLAB] ? 30 : 0;
	cptr->total_research = research;

	// Fixed output of mines and automated factories does not pollute
	flat = bld[BUILDING_AUTOMATED_FACTORY] ? 5 : 0;
	flat += bld[BUILDING_ROBO_MINER_PLANT] ? 10 : 0;
	flat += bld[BUILDING_DEEP_CORE_MINE] ? 15 : 0;
	flat += bld[BUILDING_RECYCLOTRON] ? cptr->population : 0;
	industry += bld[BUILDING_ROBOTIC_FACTORY] ?
		roboticFactoryOutput[planet->minerals] : 0;
	pollution = industry;
	industry += flat;

	if (pptr->traits[TRAIT_TOLERANT] || bld[BUILDING_CORE_WASTE_DUMP]) {
		pollution = 0;
	}

	pollution /= bld[BUILDING_ATMOSPHERE_RENEWER] ? 4 : 1;
	pollution /= bld[BUILDING_POLLUTION_PROCESSOR] ? 2 : 1;
	pollution -= 2 * (planet->size + 1) *
		(pptr->knowsTechnology(TECH_NANO_DISASSEMBLERS) ? 2 : 1);
	pollution = pollution > 0 ? (pollution + 1) / 2 : 0;
	industry -= pollution;
	cptr->pollution = pollution;
	cptr->tax_revenue = industry * pptr->taxRate / 100;
	cptr->net_industry = industry - cptr->tax_revenue;
	money += cptr->tax_revenue;

	if (cptr->build_queue[0] == PRODUCT_TRADE_GOODS ||
		cptr->build_queue[0] == PRODUCT_NONE) {
		consumption = MIN(cptr->industry_consumption,
			cptr->net_industry);
		flat = cptr->net_industry - consumption;
		money += pptr->traits[TRAIT_FANTASTIC_TRADERS] ? flat :
			(flat + 1) / 2;
	}

	cptr->total_revenue = money;
	cptr->upkeep = 0;

	for (i = 0; i < MAX_BUILDINGS; i++) {
		cptr->upkeep += bld[i] ? buildingInfo[i].maintenance : 0;
	}

	cptr->upkeep += cptr->upkeep * climateMaintenance[planet->climate] /
		100;
	cptr->budget_deficit = cptr->upkeep - cptr->total_revenue;
}

void GameState::updateGrowth(unsigned colony_id, int food_shortage) {
	Colony *cptr = _colonies + colony_id;
	const Player *race;
	unsigned i, counts[MAX_RACES] = {0};
	int percent, growth, max_pop, pop = cptr->population;

	memset(cptr->pop_growth, 0, sizeof(cptr->pop_growth));

	if (cptr->is_outpost || !pop) {
		return;
	}

	max_pop = planetMaxPop(cptr->planet, cptr->owner);

	for (i = 0; i < cptr->population; i++) {
		counts[cptr->colonists[i].race]++;
	}

	for (i = 0; i < _playerCount; i++) {
		if (!counts[i]) {
			continue;
		}

		race = _players + i;
		growth = 0;

		if (pop < max_pop) {
			growth = sqrt(2000.0 * counts[i] * (max_pop - pop) /
				max_pop);
			percent = race->traits[TRAIT_POPULATION];

			if (race->knowsTechnology(TECH_UNIVERSAL_ANTIDOTE)) {
				percent += 50;
			} else if (race->knowsTechnology(TECH_MICROBIOTICS)) {
				percent += 25;
			}

			if (cptr->build_queue[0] == PRODUCT_HOUSING) {
				percent += 40 * cptr->net_industry / pop;
			}

			percent += _players[cptr->owner].objective !=
				OBJECTIVE_HUMAN ? _settings.difficulty : 0;
			growth = growth * (100 + percent) / 100;
			growth += cptr->buildings[BUILDING_CLONING_CENTER] ?
				100 : 0;
		} else if (pop > max_pop) {
			growth = -STARVATION_LOSS * (pop - max_pop);
		}

		// All races suffer from starvation proportionally
		growth -= STARVATION_LOSS * food_shortage * (int)counts[i] /
			pop;
		cptr->pop_growth[i] = growth;
	}
}

void GameState::updateEconomy(unsigned player_id) {
	unsigned i, freighters, shipped;
	int balance, need, surplus = 0, shortage = 0, food_income;
	int counts = 0, points = 0;
	Player *pptr = _players + player_id;
	Colony *cptr;

	pptr->foodProduced = pptr->industryProduced = 0;
	pptr->researchProduced = pptr->bcProduced = 0;
	pptr->buildingMaintenance = 0;
	pptr->surplusFood = 0;

	for (i = 0; i < _colonyCount; i++) {
		cptr = _colonies + i;

		if (!cptr->isActive() || cptr->owner != player_id) {
			continue;
		}

		updateColony(i);
		balance = cptr->total_food - cptr->food_consumption;
		surplus += MAX(balance, 0);
		shortage += MAX(-balance, 0);
		counts += cptr->population;
		pptr->foodProduced += cptr->total_food;
		pptr->surplusFood += balance;
		pptr->industryProduced += cptr->net_industry;
		pptr->researchProduced += cptr->total_research;
		pptr->bcProduced += cptr->total_revenue;
		pptr->buildingMaintenance += cptr->upkeep;
	}

	// Freighter demand may be higher than the number of ships
	need = MIN(surplus, shortage);
	pptr->surplusFreighters = pptr->totalFreighters -
		FREIGHTER_FLEET_SIZE * pptr->settlersFreighted;
	freighters = MAX(0, pptr->surplusFreighters);
	shipped = MIN((unsigned)need, freighters);
	pptr->surplusFreighters -= need;
	pptr->foodFreighted = shipped;
	pptr->freighterMaintenance = shipped / 2;
	pptr->totalPop = counts;

	for (i = 0; i < _colonyCount; i++) {
		cptr = _colonies + i;

		if (!cptr->isActive() || cptr->owner != player_id) {
			continue;
		}

		balance = cptr->total_food - cptr->food_consumption;
		cptr->food_imported = -balance;

		if (balance < 0) {
			cptr->food_imported = MIN((unsigned)-balance, shipped);
			shipped -= cptr->food_imported;
			balance += cptr->food_imported;
		}

		updateGrowth(i, MAX(0, -balance));
	}

	food_income = MAX(0, pptr->surplusFood);
	pptr->bcProduced += pptr->traits[TRAIT_FANTASTIC_TRADERS] ?
		food_income : food_income / 2;

	for (i = 0; i < _shipCount; i++) {
		if (_ships[i].owner == player_id && _ships[i].isActive()) {
			points += _ships[i].design.size + 1;
		}
	}

	pptr->usedCommandPoints = points;
	pptr->shipMaintenance = COMMAND_POINT_COST *
		MAX(0, points - (int)pptr->commandPoints);
	pptr->spyMaintenance = 0;

	for (i = 0; i < MAX_PLAYERS; i++) {
		pptr->spyMaintenance += pptr->spies[i] & ~SPY_MISSION_MASK;
	}

	pptr->totalMaintenance = pptr->buildingMaintenance +
		pptr->freighterMaintenance + pptr->shipMaintenance +
		pptr->spyMaintenance + pptr->tributeCost +
		pptr->officerMaintenance;
	pptr->surplusBC = pptr->bcProduced - pptr->totalMaintenance;
}

int GameState::shipCost(unsigned player_id, unsigned base) const {
	switch (_players[player_id].traits[TRAIT_GOVERNMENT]) {
	case GOVERNMENT_FEUDALISM:
		return (2 * base + 2) / 3;

	case GOVERNMENT_CONFEDERATION:
		return (base + 2) / 3;
	}

	return base;
}

int GameState::shipBuildCost(unsigned player_id, unsigned type,
	unsigned blueprint) const {

	unsigned cost = SUPPORT_SHIP_COST;

	if (type == ShipType::COMBAT_SHIP) {
		cost = _players[player_id].blueprints[blueprint].cost;
	} else if (type == ShipType::COLONY_SHIP) {
		cost = COLONY_SHIP_COST;
	}

	return shipCost(player_id, cost);
}

int GameState::buildCost(unsigned colony_id, int item) const {
	const Colony *cptr = _colonies + colony_id;

	if (item == BUILDING_TERRAFORMING) {
		return TERRAFORM_STEP_COST *
			(_planets[cptr->planet].terraforms + 1);
	} else if (item > 0 && item < MAX_BUILDINGS) {
		return buildingInfo[item].cost;
	}

	if (item <= PRODUCT_SHIP_BASE &&
		item > PRODUCT_SHIP_BASE - _shipCount) {
		return _ships[PRODUCT_SHIP_BASE - item].design.cost;
	}

	switch (item) {
	case PRODUCT_SPY:
		return SPY_COST;

	case PRODUCT_FREIGHTERS:
		return FREIGHTER_COST;
	}

	return TRADE_GOODS_COST;
}

int GameState::buildTime(unsigned colony_id) const {
	const Colony *cptr = _colonies + colony_id;
	int remains, speed = cptr->net_industry - cptr->industry_consumption;

	if (!buildCost(colony_id, cptr->build_queue[0])) {
		return -1;
	}

	remains = buildCost(colony_id, cptr->build_queue[0]) -
		cptr->build_progress;

	if (remains <= 0) {
		return 1;
	}

	return speed > 0 ? (remains + speed - 1) / speed : -1;
}

int GameState::purchaseCost(unsigned colony_id) const {
	const Colony *cptr = _colonies + colony_id;
	int cost = buildCost(colony_id, cptr->build_queue[0]);
	int progress = cptr->build_progress;

	if (progress >= cost) {
		return 0;
	}

	// The first 10% are the most expensive, then the unit price slowly
	// decreases until half of the project is finished
	if (10 * progress < cost) {
		return 4 * cost - 10 * progress;
	} else if (2 * progress < cost) {
		return (7 * cost - 10 * progress) / 2;
	}

	return 2 * (cost - progress);
}

int GameState::purchaseProduction(unsigned colony_id) {
	Colony *cptr = _colonies + colony_id;
	Player *pptr = _players + cptr->owner;
	int price = purchaseCost(colony_id);
	int cost = buildCost(colony_id, cptr->build_queue[0]);

	if (price <= 0 || price > pptr->BC) {
		return 0;
	}

	pptr->BC -= price;
	cptr->bought_progress = cost - cptr->build_progress;
	cptr->build_progress = cost;
	return 1;
}

int GameState::colonyBaseTarget(unsigned colony_id) const {
	const Star *sptr = _starSystems +
		_planets[_colonies[colony_id].planet].star;
	int i, id, best = -1;
	unsigned pop, best_pop = 0;

	for (i = 0; i < MAX_ORBITS; i++) {
		id = sptr->planetIndex[i];

		if (id < 0 || _planets[id].type != PlanetType::HABITABLE ||
			_planets[id].colony >= 0) {
			continue;
		}

		pop = planetMaxPop(id, _colonies[colony_id].owner);

		if (best < 0 || pop > best_pop) {
			best = id;
			best_pop = pop;
		}
	}

	return best;
}

int GameState::canBuild(unsigned colony_id, int item) const {
	const Colony *cptr = _colonies + colony_id;
	const Planet *planet = _planets + cptr->planet;
	const Player *pptr = _players + cptr->owner;
	const uint8_t *bld = cptr->buildings;
	unsigned i;

	if (cptr->is_outpost) {
		return 0;
	}

	switch (item) {
	case PRODUCT_TRADE_GOODS:
	case PRODUCT_HOUSING:
	case PRODUCT_SPY:
		return 1;

	case PRODUCT_FREIGHTERS:
		return !!pptr->knowsTechnology(TECH_FREIGHTERS);
	}

	if (item <= 0 || item >= MAX_BUILDINGS || bld[item] ||
		!pptr->knowsTechnology(buildingInfo[item].tech)) {
		return 0;
	}

	switch (item) {
	case BUILDING_CAPITOL:
		for (i = 0; i < _colonyCount; i++) {
			if (_colonies[i].isActive() &&
				_colonies[i].owner == cptr->owner &&
				_colonies[i].buildings[BUILDING_CAPITOL]) {
				return 0;
			}
		}

		return !isUnification(pptr);

	case BUILDING_COLONY_BASE:
		return colonyBaseTarget(colony_id) >= 0;

	case BUILDING_STAR_BASE:
		return !bld[BUILDING_BATTLESTATION] &&
			!bld[BUILDING_STAR_FORTRESS];

	case BUILDING_BATTLESTATION:
		return !bld[BUILDING_STAR_FORTRESS];

	case BUILDING_RADIATION_SHIELD:
		return !bld[BUILDING_FLUX_SHIELD] &&
			!bld[BUILDING_BARRIER_SHIELD];

	case BUILDING_FLUX_SHIELD:
		return !bld[BUILDING_BARRIER_SHIELD];

	case BUILDING_GRAVITY_GENERATOR:
		return pptr->gravityPenalty(planet->gravity) < 0;

	case BUILDING_SOIL_ENRICHMENT:
		return planet->foodbase &&
			!(planet->flags & PLANET_SOIL_ENRICHED);

	case BUILDING_TERRAFORMING:
		return planet->climate >= BARREN && planet->climate < TERRAN;

	case BUILDING_GAIA_TRANSFORMATION:
		return planet->climate == TERRAN;

	case BUILDING_HOLO_SIMULATOR:
	case BUILDING_PLEASURE_DOME:
		return !isUnification(pptr);

	case BUILDING_POLLUTION_PROCESSOR:
	case BUILDING_ATMOSPHERE_RENEWER:
	case BUILDING_CORE_WASTE_DUMP:
		return !pptr->traits[TRAIT_TOLERANT];

	case BUILDING_CURRENCY_EXCHANGE:	// empire-wide achievement
	case BUILDING_FOOD_REPLICATORS:		// FIXME: not implemented yet
	case BUILDING_ARTIFICIAL_PLANET:	// FIXME: not implemented yet
	case BUILDING_ALIEN_CONTROL_CENTER:	// FIXME: not implemented yet
		return 0;
	}

	return 1;
}

int GameState::canBuildShip(unsigned colony_id, unsigned type,
	unsigned blueprint) const {

	const Colony *cptr = _colonies + colony_id;
	const Player *pptr = _players + cptr->owner;
	const uint8_t *bld = cptr->buildings;

	if (cptr->is_outpost) {
		return 0;
	}

	switch (type) {
	case ShipType::COLONY_SHIP:
		return !!pptr->knowsTechnology(TECH_COLONY_SHIP);

	case ShipType::OUTPOST_SHIP:
		return !!pptr->knowsTechnology(TECH_OUTPOST_SHIP);

	case ShipType::TRANSPORT_SHIP:
		return pptr->knowsTechnology(TECH_TRANSPORT) &&
			bld[BUILDING_MARINE_BARRACKS];

	case ShipType::COMBAT_SHIP:
		if (blueprint >= MAX_PLAYER_BLUEPRINTS ||
			!pptr->blueprints[blueprint].name[0]) {
			return 0;
		}

		// Large ships need a shipyard in orbit
		return pptr->blueprints[blueprint].size < 2 ||
			bld[BUILDING_STAR_BASE] ||
			bld[BUILDING_BATTLESTATION] ||
			bld[BUILDING_STAR_FORTRESS];
	}

	return 0;
}

int GameState::queueLength(unsigned colony_id) const {
	int i;

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		if (_colonies[colony_id].build_queue[i] == PRODUCT_NONE) {
			break;
		}
	}

	return i;
}

int GameState::queueProduct(unsigned colony_id, int item) {
	Colony *cptr = _colonies + colony_id;
	int length = queueLength(colony_id);

	if (!canBuild(colony_id, item) ||
		(item > 0 && cptr->queuePosition(item) >= 0)) {
		return 0;
	}

	// Trade goods and housing never end, replace them with real projects
	if (length && (cptr->build_queue[length - 1] == PRODUCT_TRADE_GOODS ||
		cptr->build_queue[length - 1] == PRODUCT_HOUSING)) {
		cptr->build_queue[--length] = PRODUCT_NONE;
	}

	if (length >= MAX_BUILD_QUEUE) {
		return 0;
	}

	cptr->build_queue[length] = item;
	updateEconomy(cptr->owner);
	return 1;
}

int GameState::queueShip(unsigned colony_id, unsigned type,
	unsigned blueprint) {

	static const char *names[] = {"", "Colony Ship", "Transport", "",
		"Outpost Ship"};
	Colony *cptr = _colonies + colony_id;
	const Player *pptr = _players + cptr->owner;
	const Star *sptr = _starSystems + _planets[cptr->planet].star;
	int length = queueLength(colony_id);
	unsigned i;
	Ship *ship;

	if (!canBuildShip(colony_id, type, blueprint)) {
		return 0;
	}

	if (length && (cptr->build_queue[length - 1] == PRODUCT_TRADE_GOODS ||
		cptr->build_queue[length - 1] == PRODUCT_HOUSING)) {
		cptr->build_queue[--length] = PRODUCT_NONE;
	}

	if (length >= MAX_BUILD_QUEUE) {
		return 0;
	}

	// Ships under construction are stored in the list of real ships
	for (i = 0; i < _shipCount; i++) {
		if (_ships[i].status == ShipState::Destroyed) {
			break;
		}
	}

	if (i >= MAX_SHIPS) {
		return 0;
	}

	ship = _ships + i;
	*ship = Ship();

	if (type == ShipType::COMBAT_SHIP) {
		ship->design = pptr->blueprints[blueprint];
	} else {
		strcpy(ship->design.name, names[type]);
		ship->design.type = type;
		ship->design.drive = pptr->bestDrive();
		ship->design.builder = cptr->owner;
		ship->design.weapons[0].type = -1;
	}

	ship->design.cost = shipBuildCost(cptr->owner, type, blueprint);
	ship->owner = cptr->owner;
	ship->status = ShipState::UnderConstruction;
	ship->star = _planets[cptr->planet].star;
	ship->x = sptr->x;
	ship->y = sptr->y;
	ship->officer = -1;
	_shipCount = MAX(_shipCount, i + 1);
	cptr->build_queue[length] = PRODUCT_SHIP_BASE - (int)i;
	updateEconomy(cptr->owner);
	return 1;
}

void GameState::shiftQueue(unsigned colony_id, unsigned pos) {
	Colony *cptr = _colonies + colony_id;

	for (; pos + 1 < MAX_BUILD_QUEUE; pos++) {
		cptr->build_queue[pos] = cptr->build_queue[pos + 1];
	}

	cptr->build_queue[pos] = PRODUCT_NONE;
}

void GameState::unqueueProduct(unsigned colony_id, unsigned pos) {
	Colony *cptr = _colonies + colony_id;
	int item;

	if (pos >= MAX_BUILD_QUEUE) {
		throw std::out_of_range("Invalid build queue position");
	}

	item = cptr->build_queue[pos];

	// Purchased products cannot be removed
	if (!pos && cptr->bought_progress) {
		return;
	}

	if (item <= PRODUCT_SHIP_BASE &&
		item > PRODUCT_SHIP_BASE - _shipCount) {
		_ships[PRODUCT_SHIP_BASE - item].status = ShipState::Destroyed;
	}

	shiftQueue(colony_id, pos);
	updateEconomy(cptr->owner);
}

void GameState::moveProduct(unsigned colony_id, unsigned from, unsigned to) {
	Colony *cptr = _colonies + colony_id;
	int item;

	if (from >= MAX_BUILD_QUEUE || to >= MAX_BUILD_QUEUE) {
		throw std::out_of_range("Invalid build queue position");
	}

	// Purchased product must stay at the front
	if (cptr->bought_progress && (!from || !to)) {
		return;
	}

	item = cptr->build_queue[from];

	// Unfinishable projects must stay at the end
	if (item > PRODUCT_SPY && item < 0) {
		return;
	}

	for (; from < to; from++) {
		cptr->build_queue[from] = cptr->build_queue[from + 1];
	}

	for (; from > to; from--) {
		cptr->build_queue[from] = cptr->build_queue[from - 1];
	}

	cptr->build_queue[to] = item;
}

int GameState::createColony(unsigned planet_id, unsigned player_id,
	int outpost) {

	unsigned i;
	Planet *planet = _planets + planet_id;
	Star *sptr = _starSystems + planet->star;
	Colony *cptr;

	if (planet->colony >= 0 ||
		(!outpost && planet->type != PlanetType::HABITABLE)) {
		return -1;
	}

	for (i = 0; i < _colonyCount && _colonies[i].planet >= 0; i++);

	if (i >= MAX_COLONIES) {
		return -1;
	}

	_colonyCount = MAX(_colonyCount, i + 1);
	cptr = _colonies + i;
	*cptr = Colony();
	cptr->owner = player_id;
	cptr->planet = planet_id;
	cptr->is_outpost = !!outpost;
	cptr->climate = planet->climate;
	cptr->finished_production = PRODUCT_NONE;
	cptr->max_farms = -1;
	cptr->prisoner_policy = 3;

	if (!outpost) {
		cptr->population = 1;
		cptr->colonists[0].race = player_id;
		cptr->colonists[0].loyalty = player_id;
		cptr->colonists[0].flags = ColonistFlags::WORKING;
		cptr->colonists[0].job = planet->foodbase ? FARMER : WORKER;
		cptr->build_queue[0] = PRODUCT_TRADE_GOODS;
	}

	planet->colony = i;

	if (sptr->owner < 0) {
		sptr->owner = player_id;
	}

	return i;
}

int GameState::colonizePlanet(unsigned ship_id, unsigned planet_id) {
	Ship *ship = _ships + ship_id;
	int ret, outpost = ship->design.type == ShipType::OUTPOST_SHIP;

	if ((!outpost && ship->design.type != ShipType::COLONY_SHIP) ||
		ship->status != ShipState::InOrbit ||
		ship->getStarID() != _planets[planet_id].star) {
		return -1;
	}

	ret = createColony(planet_id, ship->owner, outpost);

	if (ret >= 0) {
		ship->status = ShipState::Destroyed;
		rebuildFleets();
		updateEconomy(ship->owner);
	}

	return ret;
}

void GameState::finishBuilding(unsigned colony_id, unsigned building) {
	Colony *cptr = _colonies + colony_id;
	Planet *planet = _planets + cptr->planet;
	int target, enriched = !!(planet->flags & PLANET_SOIL_ENRICHED);

	switch (building) {
	case BUILDING_COLONY_BASE:
		target = colonyBaseTarget(colony_id);

		if (target >= 0) {
			createColony(target, cptr->owner, 0);
		}

		return;

	case BUILDING_SOIL_ENRICHMENT:
		planet->foodbase++;
		planet->flags |= PLANET_SOIL_ENRICHED;
		return;

	case BUILDING_TERRAFORMING:
		switch (planet->climate) {
		case BARREN:
			planet->climate = DESERT;
			break;

		case DESERT:
			planet->climate = ARID;
			break;

		case TUNDRA:
			planet->climate = SWAMP;
			break;

		default:
			planet->climate = TERRAN;
			break;
		}

		planet->terraforms++;
		planet->foodbase = climateFood[planet->climate] + enriched;
		return;

	case BUILDING_GAIA_TRANSFORMATION:
		planet->climate = GAIA;
		planet->foodbase = climateFood[GAIA] + enriched;
		return;

	case BUILDING_STAR_FORTRESS:
		cptr->buildings[BUILDING_BATTLESTATION] = 0;
		cptr->buildings[BUILDING_STAR_BASE] = 0;
		break;

	case BUILDING_BATTLESTATION:
		cptr->buildings[BUILDING_STAR_BASE] = 0;
		break;

	case BUILDING_BARRIER_SHIELD:
		cptr->buildings[BUILDING_FLUX_SHIELD] = 0;
		cptr->buildings[BUILDING_RADIATION_SHIELD] = 0;
		break;

	case BUILDING_FLUX_SHIELD:
		cptr->buildings[BUILDING_RADIATION_SHIELD] = 0;
		break;
	}

	cptr->buildings[building] = 1;

	if (building == BUILDING_MARINE_BARRACKS) {
		cptr->soldiers++;
		cptr->soldier_progress = -1;	// training starts next turn
	}
}

void GameState::autoBuild(unsigned colony_id) {
	unsigned i;
	const Planet *planet = _planets + _colonies[colony_id].planet;

	for (i = 0; autobuildList[i]; i++) {
		// Don't waste time on farms where farming is easy
		if (autobuildList[i] == BUILDING_HYDROPONIC_FARM &&
			planet->foodbase > 2) {
			continue;
		}

		if (queueProduct(colony_id, autobuildList[i])) {
			return;
		}
	}
}

void GameState::processProduction(unsigned colony_id) {
	Colony *cptr = _colonies + colony_id;
	Player *pptr = _players + cptr->owner;
	Ship *ship;
	int cost, item = cptr->build_queue[0];

	if (item == PRODUCT_NONE) {
		cptr->build_queue[0] = PRODUCT_TRADE_GOODS;
		return;
	}

	cost = buildCost(colony_id, item);

	if (!cost) {
		return;
	}

	cptr->build_progress += MAX(0, cptr->net_industry -
		cptr->industry_consumption);

	if (cptr->build_progress < cost) {
		return;
	}

	cptr->build_progress -= cost;
	cptr->bought_progress = 0;
	shiftQueue(colony_id, 0);
	cptr->finished_production = item;

	// The original game refunds the first maintenance payment
	if (item > 0) {
		pptr->BC += buildingInfo[item].maintenance;
		finishBuilding(colony_id, item);
	} else if (item == PRODUCT_FREIGHTERS) {
		pptr->BC += FREIGHTER_FLEET_SIZE;
		pptr->totalFreighters += FREIGHTER_FLEET_SIZE;
	} else if (item == PRODUCT_SPY) {
		pptr->BC++;
		pptr->spies[cptr->owner]++;
	} else {
		ship = _ships + (PRODUCT_SHIP_BASE - item);

		// Ignore broken references to ships which do not exist
		if (ship->status == ShipState::UnderConstruction) {
			ship->status = ShipState::InOrbit;
			ship->justBuilt = 1;
		}
	}

	if (cptr->build_queue[0] == PRODUCT_NONE) {
		cptr->build_queue[0] = PRODUCT_TRADE_GOODS;
	}
}

void GameState::processGrowth(unsigned colony_id) {
	Colony *cptr = _colonies + colony_id;
	Colonist *ptr;
	unsigned i, race;
	int j, victim, progress;
	static const uint8_t victimOrder[] = {WORKER, SCIENTIST, FARMER};

	for (race = 0; race < _playerCount; race++) {
		progress = cptr->race_population[race] +
			cptr->pop_growth[race];

		if (progress >= POPULATION_UNIT &&
			cptr->population < MAX_POPULATION) {

			ptr = cptr->colonists + cptr->population++;
			*ptr = Colonist();
			ptr->race = race;
			ptr->loyalty = cptr->owner;
			ptr->flags = ColonistFlags::WORKING;
			ptr->job = _planets[cptr->planet].foodbase ? FARMER :
				WORKER;
			progress -= POPULATION_UNIT;
		} else if (progress < 0 && cptr->population > 1) {
			for (i = 0, victim = -1; i < 3 && victim < 0; i++) {
				for (j = cptr->population - 1; j >= 0; j--) {
					ptr = cptr->colonists + j;

					if (ptr->race == race &&
						ptr->job == victimOrder[i]) {
						victim = j;
						break;
					}
				}
			}

			if (victim >= 0) {
				cptr->population--;
				memmove(cptr->colonists + victim,
					cptr->colonists + victim + 1,
					(cptr->population - victim) *
					sizeof(Colonist));
				cptr->colonists[cptr->population] = Colonist();
				progress += POPULATION_UNIT;
			}
		}

		// The last colonist never dies
		cptr->race_population[race] = MIN(MAX(progress, 0),
			POPULATION_UNIT - 1);
	}
}

// The original game takes new colonies only from slots reserved for the owner.
// Reserve one slot for each planet which can be colonized in the next turn.
void GameState::allocateSlots(void) {
	unsigned i, j, count, slot, counts[MAX_PLAYERS] = {0};
	uint8_t targets[MAX_STARS];
	const Ship *ship;
	const Planet *planet;

	for (i = 0; i < _playerCount; i++) {
		memset(targets, 0, sizeof(targets));

		for (j = 0, ship = _ships; j < _shipCount; j++, ship++) {
			if (ship->owner != i || ship->star >= _starSystemCount
				|| (ship->design.type != ShipType::COLONY_SHIP &&
				ship->design.type != ShipType::OUTPOST_SHIP)) {
				continue;
			}

			if (ship->status == ShipState::InOrbit ||
				(ship->status == ShipState::InTransit &&
				ship->eta <= 1)) {
				targets[ship->star] = 1;
			}
		}

		for (j = 0, planet = _planets; j < _planetCount;
			j++, planet++) {
			counts[i] += targets[planet->star] &&
				planet->colony < 0;
		}
	}

	for (i = 0; i < MAX_COLONIES; i++) {
		_colonies[i].allocatedTo = -1;
	}

	for (slot = 0, count = 1; count;) {
		for (i = 0, count = 0; i < _playerCount; i++) {
			if (!counts[i]) {
				continue;
			}

			while (slot < MAX_COLONIES &&
				_colonies[slot].planet >= 0) {
				slot++;
			}

			if (slot >= MAX_COLONIES) {
				return;
			}

			_colonies[slot++].allocatedTo = i;
			count += --counts[i];
		}
	}
}

void GameState::processColonies(void) {
	unsigned i, limit;
	Colony *cptr;

	for (i = 0; i < _colonyCount; i++) {
		cptr = _colonies + i;

		if (!cptr->isActive()) {
			continue;
		}

		cptr->finished_production = PRODUCT_NONE;
		cptr->age = MIN(cptr->age + 1, 255);

		if (cptr->is_outpost) {
			continue;
		}

		processGrowth(i);
		processProduction(i);

		limit = MAX(1, cptr->population / 2);

		if (!cptr->buildings[BUILDING_MARINE_BARRACKS] ||
			cptr->soldiers >= limit) {
			cptr->soldier_progress = 0;
		} else if (++cptr->soldier_progress >=
			SOLDIER_TRAINING_TURNS) {
			cptr->soldier_progress = 0;
			cptr->soldiers++;
		}
	}

	for (i = 0; i < _playerCount; i++) {
		if (!_players[i].eliminated) {
			updateEconomy(i);
		}
	}

	for (i = 0; i < _colonyCount; i++) {
		cptr = _colonies + i;

		if (cptr->isActive() && !cptr->is_outpost &&
			(cptr->autobuild || _players[cptr->owner].objective !=
			OBJECTIVE_HUMAN) &&
			cptr->build_queue[0] == PRODUCT_TRADE_GOODS) {
			autoBuild(i);
		}
	}
}
