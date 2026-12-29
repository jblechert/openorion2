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

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include "utils.h"
#include "tech.h"
#include "lang.h"
#include "lbx.h"
#include "gamestate.h"

// All probability tables below were measured on galaxies created by
// the original game

#define SAVEGAME_SIZE 208000
#define SAVEGAME_VERSION 0xe0
#define STAR_DATA_OFFSET 0x17ad3
#define STAR_DATA_SIZE 113
#define PLAYER_DATA_OFFSET 0x1aa0e
#define PLAYER_DATA_SIZE 3753
#define PLAYER_ATTITUDE_OFFSET 1567
#define PLAYER_BASE_TRAITS_OFFSET 2238

#define WINDOW_DATA_OFFSET 0x31b4c
#define WINDOW_DATA_LENGTH 14
#define WINDOW_COUNT 5
#define TASK_DATA_OFFSET 0x31fda
#define TASK_DATA_SIZE 9
#define TASK_COUNT 36
#define DEFAULT_INFO_PANEL 79

#define RACE_TRAITS_ARCHIVE "racestuf.lbx"
#define ASSET_RACE_TRAITS 7
#define SHIPNAMES_PER_RACE 48
#define SHIPNAMES_PER_SIZE 8

#define DESIGN_COUNT (MAX_PLAYER_BLUEPRINTS + 1)
#define STARTING_DATE 35000
#define STARTING_POPULATION 8
#define STARTING_SOLDIERS 3
#define STARTING_MONEY 50
#define STARTING_SCOUTS 2
#define STARTING_COMMAND_POINTS 6
#define WARLORD_COMMAND_POINTS 2
#define DEFAULT_PRISONER_POLICY 4
#define COLONY_SHIP_PICTURE 45
#define COLONY_SHIP_BASE_COST 500

#define PLACEMENT_ATTEMPTS 20000
#define RESERVED_SHIPS 7
#define NEIGHBOR_DISTANCE 150
#define BLACK_HOLE_RADIUS 45
#define NEBULA_CENTER_X 100
#define NEBULA_CENTER_Y 92
#define NEBULA_WIDTH 72
#define NEBULA_HEIGHT 60
#define NEBULA_IMAGE_SIZE 190

#define WORMHOLE_CHANCE 8
#define GAIA_CHANCE 35
#define TERRAN_CHANCE 15

#define MONSTER_TYPE_COUNT 5
#define LEADER_ARCHIVE "herodata.lbx"
#define LEADER_STATUS_LOST 5
#define LOST_HERO_LIMIT 35

#define ARC_FORWARD 1
#define ARC_FORWARD_EXT 2
#define ARC_ALL 15
#define ARC_BOMB 16
#define MOD_HEAVY_MOUNT 2
#define MOD_POINT_DEFENSE 4

enum {
	GUARDIAN = 9,
	AMOEBA = 10
};

struct GalaxyParams {
	unsigned width, height, sizeFactor, stars, distance;
	unsigned minNebulas, maxNebulas;
};

struct MonsterParams {
	const char *name;
	// Chance indexed by special of the guarded star system
	unsigned chance[ANCIENT_ARTIFACTS + 1];
	unsigned size, picture, computer, combatSpeed;
	uint8_t specials[5];
	ShipWeapon weapons[5];
};

struct DesignParams {
	unsigned size, combatSpeed, cost;
	int special;
	ShipWeapon weapons[4];
};

static const GalaxyParams galaxyParams[GALAXY_SIZE_COUNT] = {
	{506, 400, 10, 20, 54, 0, 1},
	{759, 600, 15, 36, 62, 1, 2},
	{1012, 800, 20, 54, 76, 1, 3},
	{1518, 1200, 30, 71, 90, 2, 4}
};

// Percent chance indexed by galaxy age and spectral class
static const unsigned starClassChance[GALAXY_AGE_COUNT][STAR_TYPE_COUNT + 1] = {
	{21, 28, 11, 8, 29, 1, 2},
	{9, 15, 17, 15, 38, 3, 3},
	{6, 6, 26, 21, 33, 3, 5}
};

static const unsigned starSizeChance[3] = {32, 40, 28};

// Number of satellites in the system
static const unsigned satelliteCounts[STAR_TYPE_COUNT][10] = {
	{0, 1, 2, 3, 3, 4, 4, 5, 5, 5},
	{0, 1, 1, 1, 2, 2, 3, 3, 4, 4},
	{1, 2, 2, 2, 3, 3, 4, 4, 5, 5},
	{2, 2, 2, 3, 3, 4, 4, 5, 5, 5},
	{0, 1, 1, 1, 2, 2, 2, 3, 3, 4},
	{0, 0, 0, 0, 0, 1, 1, 1, 1, 1}
};

static const unsigned orbitChance[GALAXY_AGE_COUNT][MAX_ORBITS] = {
	{25, 18, 17, 15, 25}, {20, 20, 20, 20, 20}, {10, 22, 30, 33, 5}
};

// Asteroid and gas giant chance by orbit
static const unsigned asteroidChance[MAX_ORBITS] = {20, 20, 30, 20, 10};
static const unsigned gasGiantChance[MAX_ORBITS] = {0, 10, 20, 30, 50};

static const unsigned planetSizeChance[PLANET_SIZE_COUNT] = {
	10, 20, 40, 20, 10
};

static const unsigned mineralChance[STAR_TYPE_COUNT][PLANET_MINERALS_COUNT] = {
	{0, 0, 40, 35, 25},
	{0, 17, 36, 32, 15},
	{0, 28, 43, 19, 10},
	{10, 34, 37, 12, 7},
	{21, 33, 38, 5, 3},
	{0, 20, 50, 20, 10}
};

static const unsigned planetGravity[PLANET_MINERALS_COUNT][PLANET_SIZE_COUNT] =
{
	{0, 0, 0, 1, 1},
	{0, 0, 1, 1, 1},
	{0, 1, 1, 1, 2},
	{1, 1, 1, 2, 2},
	{1, 1, 2, 2, 2}
};

static const unsigned climateGroups[STAR_TYPE_COUNT][MAX_ORBITS] = {
	{0, 0, 0, 0, 1},
	{0, 0, 1, 1, 2},
	{0, 1, 2, 2, 3},
	{1, 2, 2, 2, 3},
	{1, 2, 3, 3, 3},
	{2, 3, 3, 3, 3}
};

// Indexed by climate group: bombarded, hostile, life supporting, lifeless
static const unsigned climateChance[4][PLANET_CLIMATE_COUNT] = {
	{15, 55, 22, 8, 0, 0, 0, 0, 0, 0},
	{14, 38, 28, 14, 3, 0, 0, 3, 0, 0},
	{11, 14, 11, 7, 12, 12, 11, 10, 10, 2},
	{18, 0, 66, 0, 11, 5, 0, 0, 0, 0}
};

static const unsigned organicClimateChance[4][PLANET_CLIMATE_COUNT] = {
	{15, 42, 20, 23, 0, 0, 0, 0, 0, 0},
	{4, 34, 17, 24, 15, 0, 0, 6, 0, 0},
	{6, 8, 7, 12, 13, 12, 15, 15, 7, 5},
	{22, 0, 55, 0, 23, 0, 0, 0, 0, 0}
};

static const uint8_t climateFood[PLANET_CLIMATE_COUNT] = {
	0, 0, 0, 1, 1, 2, 2, 1, 2, 3
};

static const uint8_t planetSizeData[PLANET_SIZE_COUNT] = {2, 4, 5, 7, 10};

// Star special chance in tenths of percent indexed by SpecialType
static const unsigned specialChance[ANCIENT_ARTIFACTS + 1] = {
	0, 0, 45, 30, 65, 50, 50, 25, 60, 0, 40
};

// Numeric values of race trait levels
static const int populationTrait[] = {0, -50, 50, 100};
static const int farmingTrait[] = {0, -1, 2, 4};
static const int outputTrait[] = {0, -1, 1, 2};
static const int defenseTrait[] = {0, -20, 25, 50};
static const int attackTrait[] = {0, -20, 20, 50};
static const int groundTrait[] = {0, -10, 10, 20};

// Three most common personalities of each race
static const uint8_t racePersonality[RACE_COUNT][3] = {
	{4, 5, 3}, {2, 2, 3}, {2, 2, 1}, {0, 2, 1}, {5, 5, 2}, {4, 4, 3},
	{0, 0, 1}, {2, 3, 3}, {1, 1, 2}, {5, 5, 4}, {2, 2, 2}, {0, 0, 3},
	{4, 5, 3}
};

// Percent chance that a star system is guarded by a space monster, indexed
// by SpecialType
static const unsigned monsterChance[ANCIENT_ARTIFACTS + 1] = {
	0, 0, 18, 16, 23, 26, 55, 85, 10, 0, 26
};

// Properties of the best planet guarded by a monster
static const unsigned guardedSizeChance[PLANET_SIZE_COUNT] = {
	0, 0, 8, 39, 53
};
static const unsigned guardedMineralChance[PLANET_MINERALS_COUNT] = {
	0, 0, 0, 36, 64
};

static const MonsterParams guardianParams = {
	"Guardian", {0}, 4, 7, 5, 10, {0x2a, 0x20, 0x2c, 0x02, 0}, {
		{11, 2, 2, ARC_ALL, MOD_HEAVY_MOUNT, 0},
		{4, 10, 10, ARC_ALL, MOD_POINT_DEFENSE, 0},
		{20, 1, 1, ARC_ALL, 0x4500, 0},
		{20, 1, 1, ARC_ALL, 0x4500, 0},
		{13, 2, 2, ARC_ALL, 0, 0}
	}
};

// Indexed by (owner - AMOEBA)
static const MonsterParams monsterParams[] = {
	{"Amoeba", {0, 0, 5, 2, 3, 1, 0, 0, 2, 0, 1}, 2, 20, 2, 8,
		{0, 0, 0, 0, 0x80}, {
		{45, 1, 1, ARC_ALL, 0, 0}}},
	{"Crystal", {0, 0, 0, 0, 0, 0, 9, 2, 1, 0, 4}, 2, 21, 5, 12,
		{0}, {
		{42, 1, 1, ARC_ALL, 0, 0}, {25, 5, 5, ARC_ALL, 0, 10}}},
	{"Dragon", {0, 0, 0, 2, 0, 3, 5, 0, 0, 0, 4}, 2, 22, 5, 20,
		{0}, {
		{41, 8, 8, ARC_ALL, MOD_POINT_DEFENSE, 0},
		{40, 1, 1, ARC_ALL, 0, 0}}},
	{"Eel", {0, 0, 0, 0, 9, 4, 0, 9, 0, 0, 0}, 2, 23, 4, 24,
		{0, 0, 8, 0, 0}, {
		{44, 1, 1, ARC_ALL, 0, 0}}},
	{"Hydra", {0, 0, 0, 0, 0, 0, 2, 2, 1, 0, 3}, 2, 24, 2, 8,
		{0, 4, 0, 0, 0}, {
		{43, 3, 3, ARC_ALL, 0, 0}}}
};

// Humans start with the first five designs. Computer players get one design
// for each ship size, skipping the second small ship.
static const DesignParams prewarpDesigns[DESIGN_COUNT] = {
	{0, 0, 20, 0, {}},
	{0, 0, 20, 0, {}},
	{1, 0, 70, 0, {}},
	{2, 0, 250, 0, {}},
	{3, 0, 600, 0, {}},
	{4, 0, 1500, 0, {}}
};

static const DesignParams averageDesigns[DESIGN_COUNT] = {
	{0, 10, 35, SPEC_EXTENDED_FUEL_TANKS, {
		{3, 1, 1, ARC_FORWARD, 0, 0}}},
	{0, 10, 37, 0, {
		{3, 2, 2, ARC_FORWARD, 0, 0}, {21, 1, 1, ARC_BOMB, 0, 10}}},
	{1, 8, 114, 0, {
		{3, 1, 1, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 3, 3, ARC_FORWARD, 0, 0}, {21, 2, 2, ARC_BOMB, 0, 10}}},
	{2, 6, 376, 0, {
		{14, 3, 3, ARC_BOMB, 0, 2},
		{3, 1, 1, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 5, 5, ARC_FORWARD, 0, 0}, {21, 5, 5, ARC_BOMB, 0, 10}}},
	{3, 5, 890, 0, {
		{14, 8, 8, ARC_BOMB, 0, 2},
		{3, 3, 3, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 7, 7, ARC_FORWARD, 0, 0}, {21, 9, 9, ARC_BOMB, 0, 10}}},
	{4, 4, 2155, 0, {
		{14, 20, 20, ARC_BOMB, 0, 2},
		{3, 6, 6, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 10, 10, ARC_FORWARD, 0, 0},
		{21, 20, 20, ARC_BOMB, 0, 10}}}
};

static const DesignParams postwarpDesigns[DESIGN_COUNT] = {
	{0, 12, 29, SPEC_EXTENDED_FUEL_TANKS, {
		{3, 1, 1, ARC_FORWARD, 0, 0}}},
	{0, 12, 31, 0, {
		{3, 2, 2, ARC_FORWARD, 0, 0}, {21, 1, 1, ARC_BOMB, 0, 10}}},
	{1, 10, 103, 0, {
		{3, 1, 1, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 2, 2, ARC_FORWARD_EXT, 0, 0}, {21, 4, 4, ARC_BOMB, 0, 10}}},
	{2, 8, 342, 0, {
		{14, 3, 3, ARC_BOMB, 0, 2},
		{3, 1, 1, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 4, 4, ARC_FORWARD_EXT, 0, 0}, {21, 5, 5, ARC_BOMB, 0, 10}}},
	{3, 7, 816, 0, {
		{14, 8, 8, ARC_BOMB, 0, 2},
		{3, 3, 3, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 5, 5, ARC_FORWARD_EXT, 0, 0},
		{21, 12, 12, ARC_BOMB, 0, 10}}},
	{4, 6, 1976, 0, {
		{14, 20, 20, ARC_BOMB, 0, 2},
		{3, 6, 6, ARC_FORWARD, MOD_HEAVY_MOUNT, 0},
		{3, 8, 8, ARC_FORWARD_EXT, 0, 0},
		{21, 21, 21, ARC_BOMB, 0, 10}}}
};

static const int windowData[WINDOW_COUNT][WINDOW_DATA_LENGTH] = {
	{0, -1, 480, 640, 22, 22, 0, -1000, -1000, -1000, 0, 0, 0, 0},
	{1, 0, 0, 0, -1, -1, 0, -1000, -1000, -1000, 0, 0, 0, 0},
	{2, 0, 272, 200, 22, 22, 0, -1000, -1000, -1000, 200, 39, 0, 0},
	{3, 0, 0, 0, -1, -1, 0, -1000, -1000, -1000, 0, 0, 0, 0},
	{4, 0, 0, 0, -1, -1, 0, -1000, -1000, -1000, 0, 0, 0, 0}
};

static const uint8_t prewarpTechs[] = {
	TECH_CAPITOL, TECH_COLONY_BASE, TECH_MARINE_BARRACKS, TECH_PULSE_RIFLE,
	TECH_SPY_NETWORK, TECH_STAR_BASE
};

// Topics are listed in the order of research
static const uint8_t averageTopics[] = {
	TOPIC_CHEMISTRY, TOPIC_ELECTRONICS, TOPIC_NUCLEAR_FISSION,
	TOPIC_PHYSICS, TOPIC_COLD_FUSION
};

static const uint8_t postwarpTopics[] = {
	TOPIC_ADVANCED_ENGINEERING, TOPIC_ADVANCED_CONSTRUCTION,
	TOPIC_CAPSULE_CONSTRUCTION, TOPIC_ADVANCED_FUSION,
	TOPIC_ADVANCED_MAGNETISM, TOPIC_ADVANCED_METALLURGY,
	TOPIC_MILITARY_TACTICS, TOPIC_ASTRO_BIOLOGY, TOPIC_FUSION_PHYSICS,
	TOPIC_OPTRONICS, TOPIC_TACHYON_PHYSICS
};

// Value of basic leader skills in percent of one point, indexed by skill type.
// Advanced skills are worth twice as much. The numbers are only estimates,
// the resulting total can differ from the original game by one point.
static const unsigned skillCosts[MAX_SKILL_TYPES][10] = {
	{166, 214, 114, 207, 64, 199, 191, 357, 210, 221},
	{282, 261, 195, 385, 107, 277, 143, 300, 0, 0},
	{206, 280, 307, 63, 264, 210, 315, 339, 154, 0}
};

#define TECH_SKILL_COST 197
#define EXPERIENCE_COST 27

static unsigned leaderValue(const Leader *leader) {
	unsigned i, ret = 11 + EXPERIENCE_COST * leader->expLevel();
	uint32_t special = leader->specialSkills;

	for (i = 0; i < 10; i++) {
		ret += skillCosts[0][i] *
			((leader->commonSkills >> (2 * i)) & 3);
		ret += skillCosts[leader->type ? 2 : 1][i] *
			((special >> (2 * i)) & 3);
	}

	for (i = 0; i < MAX_LEADER_TECH_SKILLS; i++) {
		ret += leader->techs[i] ? TECH_SKILL_COST : 0;
	}

	return (ret + 50) / 100;
}

static unsigned randomValue(unsigned limit) {
	return rand() % limit;
}

static unsigned randomChoice(const unsigned *chances, unsigned count) {
	unsigned i, sum = 0, value;

	for (i = 0; i < count; i++) {
		sum += chances[i];
	}

	value = randomValue(sum);

	for (i = 0; i + 1 < count && value >= chances[i]; i++) {
		value -= chances[i];
	}

	return i;
}

static void copyName(char *dest, const char *src, size_t size) {
	strncpy(dest, src, size - 1);
	dest[size - 1] = '\0';
}

static double starDistance(const Star *a, const Star *b) {
	return hypot((int)a->x - (int)b->x, (int)a->y - (int)b->y);
}

static void learnTopic(Player *pptr, unsigned topic) {
	const ResearchChoice *group = research_choices + topic;
	unsigned i;
	int next;

	for (i = 0; i < MAX_RESEARCH_CHOICES && group->choices[i]; i++) {
		pptr->techs[group->choices[i]] = RSTATE_KNOWN;
	}

	pptr->researchTopics[topic] = RSTATE_KNOWN;
	next = nextResearchTopic(topic);

	if (next >= 0 && pptr->researchTopics[next] != RSTATE_KNOWN) {
		pptr->researchTopics[next] = RSTATE_READY;
	}
}

static void initDesign(ShipDesign *design, const DesignParams *params,
	unsigned level) {

	*design = ShipDesign();
	design->size = params->size;
	design->type = ShipType::COMBAT_SHIP;
	design->drive = level;
	design->speed = level ? level + 1 : 0;
	design->computer = level ? 1 : 0;
	design->armor = level > 1 ? 2 : 1;
	design->cost = params->cost;
	design->baseCombatSpeed = params->combatSpeed;
	design->buildDate = STARTING_DATE;
	memcpy(design->weapons, params->weapons, sizeof(params->weapons));

	if (params->special) {
		design->specials[params->special / 8] |=
			1 << (params->special % 8);
	}
}

static void putUint16(uint8_t *ptr, unsigned value) {
	ptr[0] = value & 0xff;
	ptr[1] = (value >> 8) & 0xff;
}

// Set default values of unknown fields so that the original game can load
// and play the saved game
void GameState::createTemplate(void) {
	unsigned i, j, seed = rand();
	uint8_t *ptr;

	delete[] _rawData;
	_rawData = NULL;
	_rawSize = SAVEGAME_SIZE;
	_rawData = new uint8_t[_rawSize];
	memset(_rawData, 0, _rawSize);

	_rawData[0xe1] = 1;
	_rawData[0xe4] = 1;
	putUint16(_rawData + 0x108, seed);
	putUint16(_rawData + 0x10a, seed >> 16);
	memcpy(_rawData + 0x257, _rawData + 0x108, 4);
	_rawData[0x10c] = 2;
	_rawData[0x10e] = 1;
	_rawData[0x110] = 0x82;

	for (i = 0; i < MAX_STARS; i++) {
		memset(_rawData + STAR_DATA_OFFSET + i * STAR_DATA_SIZE + 100,
			0xff, 2);
	}

	for (i = 0; i < _playerCount; i++) {
		ptr = _rawData + PLAYER_DATA_OFFSET + i * PLAYER_DATA_SIZE;

		for (j = 0; j < _playerCount; j++) {
			putUint16(ptr + 553 + 4 * j, STARTING_DATE);
		}

		ptr[1429 + i] = 1;

		if (_settings.techLevel >= TECHLEVEL_POSTWARP) {
			ptr[803] = 1;
			ptr[804] = 6;
		} else if (_settings.techLevel >= TECHLEVEL_AVERAGE) {
			ptr[804] = 4;
		}

		ptr[1438] = ptr[1441] = 0xff;
		ptr[1439] = 1;
		ptr[1440] = 2;
		ptr[1442] = 8;
		ptr[1476] = 8;
		ptr[1512] = 7;
		ptr[1514] = 2;
		ptr[1548] = 1;
		memset(ptr + 1991, 0xff, 2);
		ptr[1995] = 0xff;
		memset(ptr + 2020, 0xff, _playerCount);
		memset(ptr + 2038, 0xff, _playerCount);
		memset(ptr + 2103, 0xff, 2 * _playerCount);
		memset(ptr + 2199, 0xff, _playerCount);
		memset(ptr + 3697, 0xff, 2);
	}

	// State of windows in the original game
	ptr = _rawData + WINDOW_DATA_OFFSET;

	for (i = 0; i < WINDOW_COUNT; i++) {
		for (j = 0; j < WINDOW_DATA_LENGTH; j++) {
			putUint16(ptr, windowData[i][j]);
			ptr += 2;
		}
	}

	for (i = 0; i < WINDOW_COUNT; i++) {
		putUint16(ptr + 2 * i, i);
	}

	// Unused records
	ptr = _rawData + TASK_DATA_OFFSET;

	for (i = 0; i < TASK_COUNT; i++, ptr += TASK_DATA_SIZE) {
		memset(ptr, 0xff, TASK_DATA_SIZE);
		ptr[1] = ptr[2] = 0;
	}

	_rawData[0x32842] = 25;
	putUint16(_rawData + 0x3284a, STARTING_DATE);
}

void GameState::createStars(void) {
	const GalaxyParams *params = galaxyParams + _settings.galaxySize;
	unsigned i, j, attempt, distance = params->distance;
	unsigned marginX = params->width / 20, marginY = params->height / 18;
	Star *sptr;

	_galaxy.width = params->width;
	_galaxy.height = params->height;
	_galaxy.sizeFactor = params->sizeFactor;
	_galaxy.nebulaCount = params->minNebulas +
		randomValue(params->maxNebulas - params->minNebulas + 1);

	for (i = 0; i < _galaxy.nebulaCount; i++) {
		_galaxy.nebulas[i].x = randomValue(params->width -
			NEBULA_IMAGE_SIZE);
		_galaxy.nebulas[i].y = randomValue(params->height -
			NEBULA_IMAGE_SIZE);
		_galaxy.nebulas[i].type = randomValue(NEBULA_TYPE_COUNT);
	}

	_starSystemCount = params->stars;

	for (i = 0, attempt = 0; i < _starSystemCount; attempt++) {
		sptr = _starSystems + i;

		// The galaxy is too crowded, allow shorter distance
		if (attempt >= PLACEMENT_ATTEMPTS) {
			attempt = 0;
			distance--;
		}

		// Orion is always near the center of the galaxy
		if (!i) {
			sptr->x = params->width * (35 + randomValue(31)) / 100;
			sptr->y = params->height * (35 + randomValue(31)) /
				100;
		} else {
			sptr->x = marginX + randomValue(params->width -
				2 * marginX);
			sptr->y = marginY + randomValue(params->height -
				2 * marginY);
		}

		for (j = 0; j < i; j++) {
			if (starDistance(sptr, _starSystems + j) < distance) {
				break;
			}
		}

		if (j < i) {
			continue;
		}

		sptr->size = randomChoice(starSizeChance, 3);
		sptr->pictureType = randomValue(3);
		sptr->spectralClass = randomChoice(
			starClassChance[_settings.galaxyAge],
			STAR_TYPE_COUNT + 1);
		sptr->owner = -1;
		sptr->wormhole = -1;
		sptr->colonizePlayer = -1;

		for (j = 0; j < MAX_PLAYERS; j++) {
			sptr->relocateShipTo[j] = 0xffff;
			sptr->surrenderTo[j] = j < _playerCount ? 0xff : 0;
		}

		for (j = 0; j < _galaxy.nebulaCount; j++) {
			double dx = ((int)sptr->x - _galaxy.nebulas[j].x -
				NEBULA_CENTER_X) / (double)NEBULA_WIDTH;
			double dy = ((int)sptr->y - _galaxy.nebulas[j].y -
				NEBULA_CENTER_Y) / (double)NEBULA_HEIGHT;

			sptr->inNebula |= dx * dx + dy * dy < 1;
		}

		i++;
		attempt = 0;
	}

	// The Guardian needs a planet to protect
	if (_starSystems[0].spectralClass == SpectralClass::BlackHole) {
		_starSystems[0].spectralClass = SpectralClass::Yellow;
	}
}

void GameState::selectHomes(unsigned *homes) const {
	unsigned i, j, k, neighbors, pick;
	unsigned best[3] = {0};
	double dist, minDist, score[3];
	const Star *sptr;

	for (i = 0; i < _playerCount; i++) {
		score[0] = score[1] = score[2] = -1;

		// Find the most remote stars, with other stars nearby
		for (j = 1; j < _starSystemCount; j++) {
			sptr = _starSystems + j;
			minDist = i ? 1e6 : starDistance(sptr, _starSystems);

			for (k = 0; k < i; k++) {
				dist = starDistance(sptr,
					_starSystems + homes[k]);
				minDist = MIN(minDist, dist);
			}

			if (minDist <= 0) {
				continue;
			}

			for (k = 1, neighbors = 0; k < _starSystemCount; k++) {
				neighbors += k != j &&
					_starSystems[k].spectralClass !=
					SpectralClass::BlackHole &&
					starDistance(sptr, _starSystems + k) <=
					NEIGHBOR_DISTANCE * 4 / 5;
			}

			minDist /= neighbors ? 1 : 10;

			for (k = 0; k < 3 && minDist <= score[k]; k++);

			if (k < 3) {
				memmove(score + k + 1, score + k,
					(2 - k) * sizeof(double));
				memmove(best + k + 1, best + k,
					(2 - k) * sizeof(unsigned));
				score[k] = minDist;
				best[k] = j;
			}
		}

		pick = randomValue(i ? 2 : 3);
		homes[i] = score[pick] > 0.8 * score[0] ? best[pick] : best[0];
	}
}

unsigned GameState::createPlanet(unsigned star_id, unsigned orbit,
	unsigned type) {

	int organic = _settings.galaxyAge == GALAXY_ORGANIC_RICH;
	Star *sptr = _starSystems + star_id;
	Planet *planet = _planets + _planetCount;

	*planet = Planet();
	planet->star = star_id;
	planet->orbit = orbit;
	planet->type = type;
	planet->minerals = randomChoice(mineralChance[sptr->spectralClass],
		PLANET_MINERALS_COUNT);
	planet->bg = randomValue(MAX_PLANET_BGS);
	planet->unknown1 = climateGroups[sptr->spectralClass][orbit];
	planet->climate = randomChoice(organic ?
		organicClimateChance[planet->unknown1] :
		climateChance[planet->unknown1], PLANET_CLIMATE_COUNT);
	planet->foodbase = type == PlanetType::HABITABLE ?
		climateFood[planet->climate] : 0;
	planet->size = randomChoice(planetSizeChance, PLANET_SIZE_COUNT);
	planet->gravity = planetGravity[planet->minerals][planet->size];
	planet->unknown2 = planetSizeData[planet->size];
	sptr->planetIndex[orbit] = _planetCount;
	return _planetCount++;
}

int GameState::createSpecial(unsigned star_id) {
	unsigned i, chances[ANCIENT_ARTIFACTS + 1], special, sum = 0;
	unsigned count = 0, options[MAX_ORBITS];
	Star *sptr = _starSystems + star_id;

	memcpy(chances, specialChance, sizeof(chances));

	for (i = 0; i <= ANCIENT_ARTIFACTS; i++) {
		sum += chances[i];
	}

	chances[NO_SPECIAL] = 1000 - sum;
	special = randomChoice(chances, ANCIENT_ARTIFACTS + 1);

	switch (special) {
	case NO_SPECIAL:
	case SPACE_DEBRIS:
	case PIRATE_CACHE:
	case LOST_HERO:
		sptr->special = special;
		return special;
	}

	for (i = 0; i < MAX_ORBITS; i++) {
		const Planet *planet = getOrbitingPlanet(star_id, i);

		if (!planet || planet->type != PlanetType::HABITABLE) {
			continue;
		}

		// Natives and refugees need some food
		if ((special == NATIVES || special == SPLINTER_COLONY) &&
			(!planet->foodbase || !planet->size)) {
			continue;
		}

		options[count++] = sptr->planetIndex[i];
	}

	if (!count) {
		return NO_SPECIAL;
	}

	_planets[options[randomValue(count)]].special = special;
	sptr->special = special;
	return special;
}

void GameState::createSystem(unsigned star_id, int home) {
	Star *sptr = _starSystems + star_id;
	unsigned i, count, orbit, type, value, options[MAX_ORBITS];

	if (sptr->spectralClass == SpectralClass::BlackHole) {
		return;
	}

	count = satelliteCounts[sptr->spectralClass][randomValue(10)];
	count = home ? MAX(count, 2) : count;
	count = star_id ? count : MAX(count, 1);
	memcpy(options, orbitChance[_settings.galaxyAge], sizeof(options));

	for (i = 0; i < count; i++) {
		orbit = randomChoice(options, MAX_ORBITS);
		options[orbit] = 0;
		value = randomValue(100);

		if (value < asteroidChance[orbit]) {
			type = PlanetType::ASTEROIDS;
		} else if (value < asteroidChance[orbit] +
			gasGiantChance[orbit]) {
			type = PlanetType::GAS_GIANT;
		} else {
			type = PlanetType::HABITABLE;
		}

		// The first planet of Orion is the homeworld of the Ancients,
		// home systems must have a habitable planet as well
		if (!i && (home || !star_id)) {
			type = PlanetType::HABITABLE;
		}

		createPlanet(star_id, orbit, type);

		if (!i && !star_id) {
			Planet *planet = _planets + _planetCount - 1;

			planet->size = HUGE_PLANET;
			planet->minerals = ULTRA_RICH;
			planet->climate = GAIA;
			planet->gravity = NORMAL_G;
			planet->foodbase = climateFood[GAIA];
			planet->unknown2 = planetSizeData[HUGE_PLANET];
			planet->special = ORION_SPECIAL;
			sptr->special = ORION_SPECIAL;
		}
	}
}

void GameState::createWormholes(void) {
	unsigned i, j, count = 0, options[MAX_STARS], a, b;

	for (i = 1; i < _starSystemCount; i++) {
		if (!_starSystems[i].special && !_starSystems[i].hasColony &&
			_starSystems[i].spectralClass !=
			SpectralClass::BlackHole) {
			options[count++] = i;
		}
	}

	for (i = 0; i < _starSystemCount && count > 1; i++) {
		if (randomValue(100) >= WORMHOLE_CHANCE) {
			continue;
		}

		j = randomValue(count);
		a = options[j];
		options[j] = options[--count];
		j = randomValue(count);
		b = options[j];
		options[j] = options[--count];
		_starSystems[a].wormhole = b;
		_starSystems[b].wormhole = a;
	}
}

void GameState::findBlockedPaths(void) {
	unsigned i, j, k;
	double dx, dy, hx, hy, length, pos;

	for (k = 0; k < _starSystemCount; k++) {
		if (_starSystems[k].spectralClass !=
			SpectralClass::BlackHole) {
			continue;
		}

		for (i = 0; i < _starSystemCount; i++) {
			hx = _starSystems[k].x - (double)_starSystems[i].x;
			hy = _starSystems[k].y - (double)_starSystems[i].y;

			for (j = 0; j < _starSystemCount; j++) {
				if (i == j || i == k || j == k) {
					continue;
				}

				dx = _starSystems[j].x -
					(double)_starSystems[i].x;
				dy = _starSystems[j].y -
					(double)_starSystems[i].y;
				length = hypot(dx, dy);
				pos = (hx * dx + hy * dy) / length;

				if (pos >= 0 && pos <= length && fabs(hx * dy -
					hy * dx) / length < BLACK_HOLE_RADIUS) {
					_starSystems[i].blackHoleBlocks[j / 8]
						|= 1 << (j % 8);
				}
			}
		}
	}
}

void GameState::nameStars(void) {
	unsigned i, j, attempt;
	const char *name;

	copyName(_starSystems[0].name, "Orion", STARS_NAME_SIZE);

	for (i = 1; i < _starSystemCount; i++) {
		// Home stars already have a name
		if (*_starSystems[i].name) {
			continue;
		}

		for (attempt = 0; attempt < PLACEMENT_ATTEMPTS; attempt++) {
			name = gameLang->starname(
				randomValue(gameLang->starnameCount()));

			for (j = 0; *name && j < _starSystemCount; j++) {
				if (!strncmp(_starSystems[j].name, name,
					STARS_NAME_SIZE - 1)) {
					break;
				}
			}

			if (*name && j >= _starSystemCount) {
				break;
			}
		}

		copyName(_starSystems[i].name, name, STARS_NAME_SIZE);
	}
}

void GameState::createMonster(unsigned star_id, unsigned owner) {
	const MonsterParams *params = owner == GUARDIAN ? &guardianParams :
		monsterParams + owner - AMOEBA;
	Ship *sptr = _ships + _shipCount++;
	unsigned i;

	*sptr = Ship();
	copyName(sptr->design.name, params->name, SHIP_NAME_SIZE);
	sptr->design.size = params->size;
	sptr->design.picture = params->picture;
	sptr->design.builder = owner;
	sptr->design.computer = params->computer;
	sptr->design.baseCombatSpeed = params->combatSpeed;
	sptr->design.buildDate = STARTING_DATE;
	memcpy(sptr->design.specials, params->specials,
		sizeof(sptr->design.specials));

	for (i = 0; i < 5; i++) {
		sptr->design.weapons[i] = params->weapons[i];
	}

	if (owner == GUARDIAN) {
		sptr->design.shield = 3;
		sptr->design.armor = 6;
	}

	sptr->owner = owner;
	sptr->status = ShipState::InOrbit;
	sptr->star = star_id;
	sptr->x = _starSystems[star_id].x;
	sptr->y = _starSystems[star_id].y;
	sptr->officer = -1;
}

// Monsters guard valuable planets
void GameState::placeMonsters(void) {
	unsigned i, j, type, count, special, value;
	unsigned options[MAX_ORBITS], chances[MONSTER_TYPE_COUNT];
	Planet *planet;

	for (i = 1; i < _starSystemCount; i++) {
		special = _starSystems[i].special;

		if (_starSystems[i].hasColony || randomValue(100) >=
			monsterChance[special]) {
			continue;
		}

		for (j = 0, count = 0; j < MAX_ORBITS; j++) {
			planet = getOrbitingPlanet(i, j);

			if (!planet || planet->type != PlanetType::HABITABLE) {
				continue;
			}

			if (planet->special) {
				options[0] = _starSystems[i].planetIndex[j];
				count = 1;
				break;
			}

			options[count++] = _starSystems[i].planetIndex[j];
		}

		if (!count) {
			continue;
		}

		for (type = 0; type < MONSTER_TYPE_COUNT; type++) {
			chances[type] = monsterParams[type].chance[special];
		}

		createMonster(i, AMOEBA + randomChoice(chances,
			MONSTER_TYPE_COUNT));

		// Improve the guarded planet
		planet = _planets + options[randomValue(count)];
		value = randomChoice(guardedSizeChance, PLANET_SIZE_COUNT);
		planet->size = MAX(planet->size, value);
		value = randomChoice(guardedMineralChance,
			PLANET_MINERALS_COUNT);
		planet->minerals = MAX(planet->minerals, value);
		value = randomValue(100);

		if (value < GAIA_CHANCE) {
			planet->climate = GAIA;
		} else if (value < GAIA_CHANCE + TERRAN_CHANCE) {
			planet->climate = TERRAN;
		}

		planet->gravity =
			planetGravity[planet->minerals][planet->size];
		planet->foodbase = climateFood[planet->climate];
		planet->unknown2 = planetSizeData[planet->size];
	}

	createMonster(0, GUARDIAN);
}

void GameState::initLeaders(void) {
	MemoryReadStream *stream;
	unsigned i, count, size, hero;

	stream = loadRawAsset(LEADER_ARCHIVE, 0);

	try {
		count = stream->readUint16LE();
		size = stream->readUint16LE();

		if (count != LEADER_COUNT || size != LEADER_DATA_SIZE) {
			throw std::runtime_error("Invalid officer data format");
		}

		for (i = 0; i < LEADER_COUNT; i++) {
			_leaders[i].load(*stream);
			_leaders[i].skillValue = leaderValue(_leaders + i);
			_leaders[i].status = -1;
			_leaders[i].playerIndex = -1;
			_leaders[i].location = -1;
		}
	} catch (...) {
		delete stream;
		throw;
	}

	delete stream;

	for (i = 0; i < _starSystemCount; i++) {
		if (_starSystems[i].special != LOST_HERO) {
			continue;
		}

		// There are always more leaders than lost heroes
		do {
			hero = randomValue(LOST_HERO_LIMIT);
		} while (_leaders[hero].status == LEADER_STATUS_LOST);

		_leaders[hero].status = LEADER_STATUS_LOST;
		_leaders[hero].location = i;
	}
}

void loadRaceTraits(int8_t *traits, unsigned race) {
	MemoryReadStream *stream;
	unsigned i, count, size;
	int level;

	if (race >= RACE_COUNT) {
		throw std::out_of_range("Invalid race ID");
	}

	stream = loadRawAsset(RACE_TRAITS_ARCHIVE, ASSET_RACE_TRAITS);

	try {
		count = stream->readUint16LE();
		size = stream->readUint16LE();

		if (count != RACE_COUNT || size != TRAITS_COUNT) {
			throw std::runtime_error("Invalid race data format");
		}

		stream->seek(race * TRAITS_COUNT, SEEK_CUR);

		for (i = 0; i < TRAITS_COUNT; i++) {
			level = stream->readSint8();
			traits[i] = level;

			if (i < TRAIT_POPULATION || i > TRAIT_SPYING) {
				continue;
			}

			if (level < 0 || level > 3) {
				throw std::runtime_error("Invalid race trait");
			}

			switch (i) {
			case TRAIT_POPULATION:
				level = populationTrait[level];
				break;

			case TRAIT_FARMING:
				level = farmingTrait[level];
				break;

			case TRAIT_SHIP_DEFENSE:
				level = defenseTrait[level];
				break;

			case TRAIT_SHIP_ATTACK:
				level = attackTrait[level];
				break;

			case TRAIT_GROUND_COMBAT:
			case TRAIT_SPYING:
				level = groundTrait[level];
				break;

			default:
				level = outputTrait[level];
				break;
			}

			traits[i] = level;
		}
	} catch (...) {
		delete stream;
		throw;
	}

	delete stream;
}

void GameState::initTechs(Player *pptr) {
	static const uint8_t governments[] = {
		TECH_CONFEDERATION, TECH_IMPERIUM, TECH_FEDERATION,
		TECH_GALACTIC_UNIFICATION
	};
	static const uint8_t farmTechs[] = {
		TECH_ANDROID_FARMERS, TECH_BIOMORPHIC_FUNGI,
		TECH_FOOD_REPLICATORS, TECH_HYDROPONIC_FARM,
		TECH_SOIL_ENRICHMENT, TECH_SUBTERRANEAN_FARMS
	};
	static const uint8_t pollutionTechs[] = {
		TECH_ATMOSPHERIC_RENEWER, TECH_CORE_WASTE_DUMPS,
		TECH_NANO_DISASSEMBLERS, TECH_POLLUTION_PROCESSOR
	};
	static const uint8_t moraleTechs[] = {
		TECH_HOLO_SIMULATOR, TECH_PLEASURE_DOME,
		TECH_VIRTUAL_REALITY_NETWORK
	};
	unsigned i, j, count, pick;
	unsigned gov = pptr->traits[TRAIT_GOVERNMENT];
	const ResearchChoice *group;

	memset(pptr->techs, RSTATE_RESEARCHABLE, sizeof(pptr->techs));
	memset(pptr->researchTopics, 1, sizeof(pptr->researchTopics));
	pptr->techs[TECH_NONE] = RSTATE_DISABLED;
	pptr->researchTopics[TOPIC_XENON_TECHNOLOGY] = 0;
	pptr->researchTopics[0] = RSTATE_KNOWN;

	// Disable useless technologies
	for (i = 0; i < 4; i++) {
		if (i != gov / 2) {
			pptr->techs[governments[i]] = RSTATE_DISABLED;
		}
	}

	for (i = 0; pptr->traits[TRAIT_LITHOVORE] && i < sizeof(farmTechs);
		i++) {
		pptr->techs[farmTechs[i]] = RSTATE_DISABLED;
	}

	for (i = 0; pptr->traits[TRAIT_TOLERANT] && i < sizeof(pollutionTechs);
		i++) {
		pptr->techs[pollutionTechs[i]] = RSTATE_DISABLED;
	}

	for (i = 0; gov >= GOVERNMENT_UNIFICATION && i < sizeof(moraleTechs);
		i++) {
		pptr->techs[moraleTechs[i]] = RSTATE_DISABLED;
	}

	if (!_settings.antarans) {
		pptr->techs[TECH_DIMENSIONAL_PORTAL] = RSTATE_DISABLED;
	}

	// Uncreative races can research only one random application
	for (i = 1; pptr->traits[TRAIT_UNCREATIVE] && i < MAX_RESEARCH_TOPICS;
		i++) {

		group = research_choices + i;

		if (group->research_all || isHyperTopic(i)) {
			continue;
		}

		for (j = 0, count = 0; j < MAX_RESEARCH_CHOICES &&
			group->choices[j]; j++) {
			count += pptr->canResearchTech(group->choices[j]);
		}

		pick = count ? randomValue(count) : 0;

		for (j = 0, count = 0; j < MAX_RESEARCH_CHOICES &&
			group->choices[j]; j++) {
			if (pptr->canResearchTech(group->choices[j]) &&
				count++ != pick) {
				pptr->techs[group->choices[j]] =
					RSTATE_DISABLED;
			}
		}
	}

	for (i = 0; i < sizeof(prewarpTechs); i++) {
		pptr->techs[prewarpTechs[i]] = RSTATE_KNOWN;
	}

	for (i = 0; i < MAX_RESEARCH_AREAS; i++) {
		pptr->researchTopics[firstResearchTopic(i)] = RSTATE_READY;
	}

	learnTopic(pptr, TOPIC_ENGINEERING);

	for (i = 0; _settings.techLevel >= TECHLEVEL_AVERAGE &&
		i < sizeof(averageTopics); i++) {
		learnTopic(pptr, averageTopics[i]);
	}

	for (i = 0; _settings.techLevel >= TECHLEVEL_POSTWARP &&
		i < sizeof(postwarpTopics); i++) {
		learnTopic(pptr, postwarpTopics[i]);
	}
}

void GameState::initPlayer(unsigned player_id, unsigned race, unsigned color) {
	static const DesignParams *designs[TECHLEVEL_COUNT] = {
		prewarpDesigns, averageDesigns, postwarpDesigns
	};
	Player *pptr = _players + player_id;
	ShipDesign *design;
	unsigned i, picture;

	copyName(pptr->name, gameLang->racename(race * RULERS_PER_RACE +
		randomValue(RULERS_PER_RACE)), PLAYER_NAME_SIZE);
	copyName(pptr->race, gameLang->estrings(ESTR_RACENAME_ALKARI + race),
		PLAYER_RACE_SIZE);
	pptr->picture = race;
	pptr->color = color;
	pptr->personality = racePersonality[race][randomValue(3)];
	pptr->objective = player_id ? randomValue(6) : OBJECTIVE_HUMAN;
	pptr->BC = STARTING_MONEY;
	pptr->infoPanel = DEFAULT_INFO_PANEL;
	loadRaceTraits(pptr->traits, race);
	memcpy(_rawData + PLAYER_DATA_OFFSET + player_id * PLAYER_DATA_SIZE +
		PLAYER_BASE_TRAITS_OFFSET, pptr->traits, TRAITS_COUNT);
	initTechs(pptr);
	pptr->commandPoints = STARTING_COMMAND_POINTS +
		(pptr->traits[TRAIT_WARLORD] ? WARLORD_COMMAND_POINTS : 0) +
		(_settings.techLevel >= TECHLEVEL_POSTWARP);

	for (i = 0; i < MAX_PLAYER_BLUEPRINTS; i++) {
		design = pptr->blueprints + i;
		initDesign(design, designs[_settings.techLevel] + i +
			(player_id && i ? 1 : 0),
			_settings.techLevel);
		design->builder = player_id;
		picture = design->size * SHIPNAMES_PER_SIZE;

		// Every small design should look different
		do {
			design->picture = picture +
				randomValue(SHIPNAMES_PER_SIZE);
		} while (i && design->picture ==
			pptr->blueprints[0].picture);

		copyName(design->name, i ? gameLang->shipname(race *
			SHIPNAMES_PER_RACE + design->picture) : "Scout",
			SHIP_NAME_SIZE);
	}
}

void GameState::createHome(unsigned player_id, unsigned star_id) {
	Player *pptr = _players + player_id;
	Star *sptr = _starSystems + star_id;
	Planet *planet = NULL;
	Colony *cptr = _colonies + _colonyCount;
	Ship *ship;
	unsigned i, planet_id, farmers, food, output;
	unsigned count = 0, options[MAX_ORBITS];

	for (i = 0; i < MAX_ORBITS; i++) {
		planet = getOrbitingPlanet(star_id, i);

		if (planet && planet->type == PlanetType::HABITABLE) {
			options[count++] = sptr->planetIndex[i];
		}
	}

	if (!count) {
		throw std::runtime_error("Home system has no planets");
	}

	planet_id = options[randomValue(count)];
	planet = _planets + planet_id;
	planet->climate = pptr->traits[TRAIT_AQUATIC] ? OCEAN : TERRAN;
	planet->size = pptr->traits[TRAIT_LARGE_HOMEWORLD] ? LARGE_PLANET :
		MEDIUM_PLANET;
	planet->minerals = ABUNDANT;
	planet->minerals += pptr->traits[TRAIT_RICH_HOMEWORLD];
	planet->gravity = NORMAL_G;
	planet->gravity -= pptr->traits[TRAIT_LOW_G] ? 1 : 0;
	planet->gravity += pptr->traits[TRAIT_HIGH_G] ? 1 : 0;
	planet->foodbase = climateFood[planet->climate];
	planet->unknown1 = 2;
	planet->unknown2 = planetSizeData[planet->size];
	planet->colony = _colonyCount++;
	sptr->special = NO_SPECIAL;

	if (pptr->traits[TRAIT_ARTIFACTS_HOMEWORLD]) {
		planet->special = ANCIENT_ARTIFACTS;
		sptr->special = ANCIENT_ARTIFACTS;
		sptr->artifactsGaveApp = 1;
	}

	pptr->homePlayerId = planet_id;
	copyName(sptr->name, gameLang->homeworlds(pptr->picture),
		STARS_NAME_SIZE);
	sptr->visited |= 1 << player_id;
	sptr->hasColony |= 1 << player_id;
	sptr->ignoreColonyShips |= 1 << player_id;
	sptr->colonizePlayer = player_id;

	*cptr = Colony();
	cptr->owner = player_id;
	cptr->planet = planet_id;
	cptr->population = STARTING_POPULATION;
	cptr->colony_type = pptr->objective == OBJECTIVE_HUMAN ? 255 : 0;
	cptr->climate = planet->climate;
	cptr->max_farms = -1;
	cptr->soldiers = STARTING_SOLDIERS;
	cptr->prisoner_policy = DEFAULT_PRISONER_POLICY;
	cptr->buildings[BUILDING_MARINE_BARRACKS] = 1;
	cptr->buildings[BUILDING_STAR_BASE] = 1;
	cptr->buildings[BUILDING_CAPITOL] =
		pptr->traits[TRAIT_GOVERNMENT] < GOVERNMENT_UNIFICATION;

	for (i = 0; i < STARTING_POPULATION; i++) {
		cptr->colonists[i].race = player_id;
		cptr->colonists[i].loyalty = player_id;
		cptr->colonists[i].flags = ColonistFlags::WORKING;
	}

	// Assign the lowest number of farmers which can feed the colony
	for (farmers = 0; farmers < STARTING_POPULATION; farmers++) {
		cptr->assignJobs(farmers, 0);
		updateColony(_colonyCount - 1);
		food = cptr->total_food;

		if (food >= cptr->food_consumption) {
			break;
		}
	}

	output = STARTING_POPULATION - farmers;
	cptr->assignJobs(farmers, (3 * output + 4) / 8);

	if (_settings.techLevel < TECHLEVEL_AVERAGE) {
		return;
	}

	for (i = 0; i <= STARTING_SCOUTS; i++) {
		ship = _ships + _shipCount++;
		*ship = Ship();
		initDesign(&ship->design, averageDesigns, 1);
		copyName(ship->design.name, "Scout", SHIP_NAME_SIZE);
		ship->design.picture = pptr->blueprints[0].picture;

		if (i >= STARTING_SCOUTS) {
			copyName(ship->design.name, "Colony Ship",
				SHIP_NAME_SIZE);
			ship->design.type = ShipType::COLONY_SHIP;
			ship->design.computer = 0;
			ship->design.picture = COLONY_SHIP_PICTURE;
			ship->design.cost = COLONY_SHIP_BASE_COST;
			ship->design.buildDate = 0;
			memset(ship->design.weapons, 0,
				sizeof(ship->design.weapons));
		}

		// The original game expects to find the last ship here
		pptr->selectedBlueprint = ship->design;
		ship->design.builder = player_id;
		ship->design.cost = shipCost(player_id, ship->design.cost);
		ship->owner = player_id;
		ship->status = ShipState::InOrbit;
		ship->star = star_id;
		ship->x = sptr->x;
		ship->y = sptr->y;
		ship->officer = -1;
	}
}

void GameState::initDiplomacy(void) {
	static const int relations[] = {0, 0, 0, 0, 0, -12, -12, 12, 12, 24,
		-24};
	unsigned i, j, k;

	for (i = 0; i < _playerCount; i++) {
		_players[i].playerContacts[i] = 1;

		for (j = 0; j < i; j++) {
			k = randomValue(sizeof(relations) / sizeof(int));
			_players[i].playerRelations[j] = relations[k];
			_players[j].playerRelations[i] = relations[k];
			_rawData[PLAYER_DATA_OFFSET + i * PLAYER_DATA_SIZE +
				PLAYER_ATTITUDE_OFFSET + j] = relations[k];
			_rawData[PLAYER_DATA_OFFSET + j * PLAYER_DATA_SIZE +
				PLAYER_ATTITUDE_OFFSET + i] = relations[k];
		}
	}
}

void GameState::newGame(const GameSettings &settings, unsigned race,
	unsigned color, const char *ruler) {

	unsigned i, j, homes[MAX_PLAYERS], races[RACE_COUNT];
	unsigned colors[MAX_PLAYERS];

	settings.validate();

	if (race >= RACE_COUNT || color >= MAX_PLAYERS) {
		throw std::out_of_range("Invalid player race or color");
	}

	_settings = settings;
	_playerCount = settings.playerCount;
	_gameConfig.version = SAVEGAME_VERSION;
	_gameConfig.stardate = STARTING_DATE;
	_gameConfig.endOfTurnSummary = 1;
	_gameConfig.endOfTurnWait = 1;
	_gameConfig.randomEvents = settings.randomEvents;
	_gameConfig.autoSelectShips = 1;
	_gameConfig.animations = 1;
	_gameConfig.showRelocationLines = 1;
	_gameConfig.showGNNReport = 1;
	_gameConfig.showOnlySeriousTurnSummary = 1;
	_colonyCount = 0;
	_planetCount = 0;
	_shipCount = 0;

	// Computer players get random races and colors
	for (i = 0; i < RACE_COUNT; i++) {
		races[i] = i;
	}

	for (i = 0; i < MAX_PLAYERS; i++) {
		colors[i] = i;
	}

	races[0] = race;
	races[race] = 0;
	colors[0] = color;
	colors[color] = 0;

	for (i = 1; i < _playerCount; i++) {
		j = i + randomValue(RACE_COUNT - i);
		race = races[j];
		races[j] = races[i];
		races[i] = race;
		j = i + randomValue(MAX_PLAYERS - i);
		color = colors[j];
		colors[j] = colors[i];
		colors[i] = color;
	}

	createTemplate();
	createStars();
	selectHomes(homes);

	for (i = 0; i < _playerCount; i++) {
		Star *home = _starSystems + homes[i];

		if (home->spectralClass == SpectralClass::Blue ||
			home->spectralClass > SpectralClass::Red) {
			home->spectralClass = SpectralClass::White +
				randomValue(4);
		}

		initPlayer(i, races[i], colors[i]);
	}

	if (ruler && *ruler) {
		copyName(_players[0].name, ruler, PLAYER_NAME_SIZE);
	}

	for (i = 0; i < _starSystemCount; i++) {
		for (j = 0; j < _playerCount && homes[j] != i; j++);

		createSystem(i, j < _playerCount);

		if (i && j >= _playerCount) {
			createSpecial(i);
		}
	}

	for (i = 0; i < _playerCount; i++) {
		createHome(i, homes[i]);
	}

	nameStars();
	createWormholes();
	findBlockedPaths();
	placeMonsters();
	initLeaders();
	initDiplomacy();

	// The original game does not initialize the build queue when it creates
	// a new colony
	for (i = _colonyCount; i < MAX_COLONIES; i++) {
		memset(_colonies[i].build_queue, 0,
			sizeof(_colonies[i].build_queue));
		_colonies[i].finished_production = 0;
	}

	for (i = _planetCount; i < MAX_PLANETS; i++) {
		_planets[i].colony = 0;
	}

	// Free ship slots are assigned to players in advance. Start with
	// 2 slots for monsters and 7 slots for each player.
	for (i = _shipCount, j = 0; i < MAX_SHIPS; i++, j++) {
		if (j < 2) {
			_ships[i].owner = MAX_PLAYERS;
		} else if (j < RESERVED_SHIPS + 2) {
			_ships[i].owner = 0;
		} else if (j < RESERVED_SHIPS * _playerCount + 2) {
			_ships[i].owner = 1 + (j - RESERVED_SHIPS - 2) %
				(_playerCount - 1);
		} else {
			_ships[i].owner = (j - RESERVED_SHIPS * _playerCount -
				2) % _playerCount;
		}
	}

	allocateSlots();

	for (i = 0; i < _playerCount; i++) {
		updateEconomy(i);
	}

	// The original game only distinguishes advanced start after setup
	_settings.techLevel = MIN(_settings.techLevel, TECHLEVEL_AVERAGE);
	validate();
	createFleets();
	setActivePlayer(0);
}
