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
#include "guimisc.h"
#include "lang.h"
#include "colony.h"

#define RACEICON_ARCHIVE "raceicon.lbx"
#define ASSET_FARMER 1
#define ASSET_WORKER 3
#define ASSET_SCIENTIST 5
#define ASSET_PRISONER 12
#define ASSET_ANDROID 169
#define ASSET_NATIVE 170
#define RACE_ASSET_COUNT 13
#define JOB_ASSET_COUNT 3

#define COLONYLIST_ARCHIVE "colsum.lbx"
#define ASSET_COLONYLIST_BG 0
#define ASSET_COLONYLIST_RETURN 1
#define ASSET_COLONYLIST_UP 2
#define ASSET_COLONYLIST_DOWN 3
#define ASSET_COLONYLIST_SORT 4
#define ASSET_COLONYLIST_BUY 11

#define BUILDQUEUE_ARCHIVE "colbldg.lbx"
#define ASSET_BUILDQUEUE_BG 0
#define ASSET_BUILDQUEUE_CANCEL 1
#define ASSET_BUILDQUEUE_AUTOBUILD 2
#define ASSET_BUILDQUEUE_OK 3

#define COLONY_LIST_FIRST_ROW 37
#define COLONY_LIST_ROW_DIST 31
#define COLONY_LIST_ROW_HEIGHT 28

#define BUILD_LIST_FIRST_ROW 18
#define BUILD_LIST_ROW_DIST 19
#define BUILD_LIST_LEFT 12
#define BUILD_LIST_RIGHT 484
#define BUILD_QUEUE_FIRST_ROW 331
#define BUILD_QUEUE_ROW_DIST 20

#define TAX_WINDOW_WIDTH 200
#define TAX_WINDOW_HEIGHT 180
#define TAX_WINDOW_ROWS 6

#define COLONY2_ARCHIVE "colony2.lbx"
#define ASSET_COLONY2_PAL 50

static const unsigned job_sprite_assets[JOB_ASSET_COUNT] = {
	ASSET_FARMER, ASSET_WORKER, ASSET_SCIENTIST
};

ColonistPickerWidget::ColonistPickerWidget(unsigned x, unsigned y,
	unsigned width, unsigned height, const Colony *cptr, unsigned job,
	const Player *players, unsigned playerCount) :
	Widget(x, y, width, height), _spriteWidth(1), _job(job),
	_colonistCount(0), _colony(cptr) {

	unsigned i, offset;
	const uint8_t *pal;
	ImageAsset palImg = gameAssets->getImage(COLONY2_ARCHIVE,
		ASSET_COLONY2_PAL);

	pal = palImg->palette();

	for (i = 0; i < playerCount; i++) {
		offset = players[i].picture * RACE_ASSET_COUNT;
		_sprites[i] = gameAssets->getImage(RACEICON_ARCHIVE,
			offset + job_sprite_assets[job], pal);
		_spriteWidth = MAX(_spriteWidth, _sprites[i]->width());
		_sprites[MAX_RACES + i] = gameAssets->getImage(RACEICON_ARCHIVE,
			offset + ASSET_PRISONER, pal);
		_spriteWidth = MAX(_spriteWidth,
			_sprites[MAX_RACES + i]->width());
	}

	_sprites[ColonistRace::ANDROID] = gameAssets->getImage(RACEICON_ARCHIVE,
		ASSET_ANDROID, pal);
	_spriteWidth = MAX(_spriteWidth,
		_sprites[ColonistRace::ANDROID]->width());
	_sprites[ColonistRace::NATIVE] = gameAssets->getImage(RACEICON_ARCHIVE,
		ASSET_NATIVE, pal);
	_spriteWidth = MAX(_spriteWidth,
		_sprites[ColonistRace::NATIVE]->width());
	update();
}

unsigned ColonistPickerWidget::spriteSpacing(unsigned count) const {
	return ::spriteSpacing(width(), _spriteWidth, count, 2);
}

void ColonistPickerWidget::update(void) {
	unsigned i, idx, flags, count;
	unsigned goffsets[MAX_COLONIST_GROUPS] = {0};
	int gindex[MAX_POPULATION];

	_colonistCount = 0;
	memset(_groupOffsets, 0, MAX_COLONIST_GROUPS * sizeof(unsigned));

	if (!_colony) {
		return;
	}

	for (i = 0; i < _colony->population; i++) {
		flags = _colony->colonists[i].flags;
		gindex[i] = -1;

		if (!(flags & ColonistFlags::WORKING)) {
			continue;
		}

		if (_colony->colonists[i].job != _job) {
			continue;
		}

		idx = (flags & ColonistFlags::PRISONER) ? MAX_RACES : 0;
		idx += _colony->colonists[i].race;
		gindex[i] = idx;
		goffsets[idx]++;
	}

	for (i = 0, count = 0; i < MAX_COLONIST_GROUPS; i++) {
		idx = count;
		count += goffsets[i];
		goffsets[i] = idx;
	}

	for (i = 0; i < _colony->population; i++) {
		if (gindex[i] >= 0) {
			_colonistIndex[goffsets[gindex[i]]++] = i;
		}
	}

	_colonistCount = count;
	_groupOffsets[0] = 0;

	for (i = 0; i < MAX_COLONIST_GROUPS - 1; i++) {
		idx = _groupOffsets[i];
		_groupOffsets[i + 1] = idx > goffsets[i] ? idx : goffsets[i];
	}
}

void ColonistPickerWidget::setColony(const Colony *cptr) {
	AutoMutex am(_mutex);

	_colonistCount = 0;
	memset(_groupOffsets, 0, MAX_COLONIST_GROUPS * sizeof(unsigned));
	_colony = cptr;
	update();
}

int *ColonistPickerWidget::pickColonists(int x) const {
	unsigned i, pos, count = _colonistCount;
	int *ret;

	if (!count) {
		return NULL;
	}

	x -= getX();
	pos = (x > 0) ? x / spriteSpacing(count) : 0;
	pos = (pos >= count) ? count - 1 : pos;
	for (i = 1; i < MAX_COLONIST_GROUPS && pos >= _groupOffsets[i]; i++);
	count = (i < MAX_COLONIST_GROUPS) ? _groupOffsets[i] : count;
	count -= pos;
	ret = new int[count + 1];
	memcpy(ret, _colonistIndex + pos, count * sizeof(int));
	ret[count] = -1;
	return ret;
}

const ImageAsset &ColonistPickerWidget::getSprite(unsigned colonist_id) const {
	unsigned idx;
	const Colonist *ptr;

	if (colonist_id >= _colony->population) {
		throw std::out_of_range("Invalid colonist ID");
	}

	ptr = _colony->colonists + colonist_id;

	if (!(ptr->flags & ColonistFlags::WORKING)) {
		throw std::runtime_error("Invalid colonist ID");
	}

	if (ptr->job != _job) {
		throw std::runtime_error("Colonist job mismatch");
	}

	idx = (ptr->flags & ColonistFlags::PRISONER) ? MAX_RACES : 0;
	return _sprites[idx + ptr->race];
}

const ImageAsset &ColonistPickerWidget::raceSprite(
	const Colonist *colonist) const {

	return _sprites[colonist->race + ((colonist->flags &
		ColonistFlags::PRISONER) ? MAX_RACES : 0)];
}

void ColonistPickerWidget::redraw(int x, int y, unsigned curtick) {
	unsigned i, idx, count, spacing;
	int x2;
	const Colonist *cptr;
	AutoMutex am(_mutex);

	if (!_colony) {
		return;
	}

	x += getX();
	y += getY();

	count = _colonistCount;
	spacing = spriteSpacing(count);

	for (i = 0, x2 = x; i < count; i++) {
		cptr = _colony->colonists + _colonistIndex[i];
		idx = (cptr->flags & ColonistFlags::PRISONER) ? MAX_RACES : 0;
		idx += cptr->race;
		_sprites[idx]->draw(x2, y);
		x2 += spacing;
	}

	if (_job == ColonistJob::FARMER && !_colony->food_per_farmer) {
		Font *fnt = gameFonts->getFont(FONTSIZE_MEDIUM);

		if (fnt->height() < height()) {
			y += (height() - fnt->height()) / 2;
		}

		fnt->centerText(x + width() / 2, y, FONT_COLOR_COLONY_LIST,
			gameLang->estrings(ESTR_NO_FARMING), OUTLINE_SHADOW, 2);
	}
}

static const uint8_t taxFrame[] = {
	RGB(0x54509c), RGB(0x3c3880), RGB(0x282460), RGB(0x181444)
};

static const unsigned jobColumnX[COLONY_JOB_COUNT] = {102, 237, 380};
static const unsigned jobColumnWidth[COLONY_JOB_COUNT] = {130, 137, 128};
static const unsigned sortButtonX[COLONY_SORT_COUNT] = {
	93, 143, 221, 263, 326, 392, 478
};

// Sort order: name, population, food, industry, research, production, income
static int colonySortValue(const Colony *cptr, unsigned order) {
	switch (order) {
	case 1:
		return cptr->population;

	case 2:
		return cptr->total_food;

	case 3:
		return cptr->net_industry;

	case 4:
		return cptr->total_research;

	case 5:
		return cptr->build_queue[0];

	case 6:
		return -cptr->budget_deficit;
	}

	return 0;
}

static void colonyName(StringBuffer &buf, const GameState *game,
	const Colony *cptr) {

	const Planet *planet = game->_planets + cptr->planet;
	const Star *sptr = game->_starSystems + planet->star;
	StringBuffer num;

	num.roman(sptr->planetSeq(planet->orbit) + 1);
	buf.printf("%s %s", sptr->name, num.c_str());
}

const char *productName(const GameState *game, int product) {
	if (product > 0 && product < MAX_BUILDINGS) {
		return gameLang->techname(TNAME_BUILDING_NONE + product);
	}

	if (product <= PRODUCT_SHIP_BASE &&
		product > PRODUCT_SHIP_BASE - game->_shipCount) {
		return game->_ships[PRODUCT_SHIP_BASE - product].design.name;
	}

	switch (product) {
	case PRODUCT_NONE:
	case PRODUCT_TRADE_GOODS:
		return "Trade Goods";

	case PRODUCT_HOUSING:
		return "Housing";

	case PRODUCT_SPY:
		return "Spy";

	case PRODUCT_FREIGHTERS:
		return "Freighter Fleet";
	}

	return "Unknown";
}

ColoniesListView::ColoniesListView(GameState *game, unsigned activePlayer) :
	_game(game), _activePlayer(activePlayer), _colonyCount(0), _scroll(0),
	_sort(0), _curslot(0), _mouseX(0), _mouseY(0), _purchase(-1),
	_held(NULL), _heldColony(-1), _heldJob(0) {

	unsigned i;

	_bg = gameAssets->getImage(COLONYLIST_ARCHIVE, ASSET_COLONYLIST_BG);

	for (i = 0; i < COLONY_LIST_ROWS; i++) {
		_buyImg[i] = gameAssets->getImage(COLONYLIST_ARCHIVE,
			ASSET_COLONYLIST_BUY + i, _bg->palette());
	}

	_game->updateEconomy(_activePlayer);
	initWidgets();
	updateList();
}

ColoniesListView::~ColoniesListView(void) {
	delete[] _held;
}

void ColoniesListView::initWidgets(void) {
	unsigned i, j, y;
	const uint8_t *pal = _bg->palette();
	Widget *w;

	for (i = 0; i < COLONY_LIST_ROWS; i++) {
		y = COLONY_LIST_FIRST_ROW + i * COLONY_LIST_ROW_DIST;
		w = createWidget(10, y, 88, COLONY_LIST_ROW_HEIGHT);
		w->setMouseOverCallback(GuiMethod(*this,
			&ColoniesListView::highlightSlot, i));
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&ColoniesListView::clickProduction, i));

		for (j = 0; j < COLONY_JOB_COUNT; j++) {
			_pickers[i][j] = new ColonistPickerWidget(
				jobColumnX[j], y, jobColumnWidth[j],
				COLONY_LIST_ROW_HEIGHT, NULL, j,
				_game->_players, _game->_playerCount);
			addWidget(_pickers[i][j]);
			_pickers[i][j]->setMouseOverCallback(GuiMethod(*this,
				&ColoniesListView::highlightSlot, i));
			_pickers[i][j]->setMouseUpCallback(MBUTTON_LEFT,
				GuiMethod(*this, &ColoniesListView::clickJob,
				i * COLONY_JOB_COUNT + j));
			_pickers[i][j]->setMouseUpCallback(MBUTTON_RIGHT,
				GuiMethod(*this,
				&ColoniesListView::cancelJob));
		}

		w = createWidget(512, y, 84, COLONY_LIST_ROW_HEIGHT);
		w->setMouseOverCallback(GuiMethod(*this,
			&ColoniesListView::highlightSlot, i));
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&ColoniesListView::clickProduction, i));

		w = createWidget(600, y - 2, _buyImg[i]->width(),
			_buyImg[i]->height());
		w->setMouseOverCallback(GuiMethod(*this,
			&ColoniesListView::highlightSlot, i));
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&ColoniesListView::clickBuy, i));
	}

	for (i = 0; i < COLONY_SORT_COUNT; i++) {
		w = createWidget(sortButtonX[i], 446, COLONYLIST_ARCHIVE,
			ASSET_COLONYLIST_SORT + i, pal, 1);
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&ColoniesListView::clickSort, i));
	}

	w = createWidget(619, 15, COLONYLIST_ARCHIVE, ASSET_COLONYLIST_UP,
		pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
		&ColoniesListView::clickScroll, -1));
	w = createWidget(618, 316, COLONYLIST_ARCHIVE, ASSET_COLONYLIST_DOWN,
		pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
		&ColoniesListView::clickScroll, 1));
	w = createWidget(531, 445, COLONYLIST_ARCHIVE,
		ASSET_COLONYLIST_RETURN, pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
		&ColoniesListView::clickReturn));
}

int ColoniesListView::slotColony(int slot) const {
	if (slot < 0 || _scroll + slot >= _colonyCount) {
		return -1;
	}

	return _colonies[_scroll + slot];
}

void ColoniesListView::updateList(void) {
	unsigned i, j, id;
	int diff;
	StringBuffer a, b;

	_colonyCount = 0;

	for (i = 0; i < _game->_colonyCount; i++) {
		const Colony *cptr = _game->_colonies + i;

		if (!cptr->isActive() || cptr->owner != _activePlayer ||
			cptr->is_outpost) {
			continue;
		}

		// The list is short, insertion sort is good enough
		colonyName(a, _game, cptr);

		for (j = _colonyCount++; j > 0; j--) {
			id = _colonies[j - 1];
			diff = colonySortValue(cptr, _sort) -
				colonySortValue(_game->_colonies + id, _sort);

			if (!diff) {
				colonyName(b, _game, _game->_colonies + id);
				diff = strcmp(b.c_str(), a.c_str());
			}

			if (diff <= 0) {
				break;
			}

			_colonies[j] = id;
		}

		_colonies[j] = i;
	}

	updatePickers();
}

void ColoniesListView::updatePickers(void) {
	unsigned i, j;
	int id;

	for (i = 0; i < COLONY_LIST_ROWS; i++) {
		id = slotColony(i);

		for (j = 0; j < COLONY_JOB_COUNT; j++) {
			_pickers[i][j]->setColony(id < 0 ? NULL :
				_game->_colonies + id);
		}
	}
}

// Give held colonists a new job, or return them if the job is negative
void ColoniesListView::dropColonists(int job) {
	unsigned i;
	Colony *cptr;

	if (!_held) {
		return;
	}

	cptr = _game->_colonies + _heldColony;

	for (i = 0; _held[i] >= 0; i++) {
		cptr->colonists[_held[i]].flags |= ColonistFlags::WORKING;

		if (job >= 0) {
			cptr->colonists[_held[i]].job = job;
		}
	}

	delete[] _held;
	_held = NULL;
	_game->updateEconomy(_activePlayer);
	updatePickers();
}

void ColoniesListView::open(void) {
	updatePickers();
}

void ColoniesListView::redrawSlot(unsigned slot) {
	int turns, y, id = slotColony(slot);
	unsigned color;
	const Colony *cptr;
	Font *fnt, *smallFnt;
	StringBuffer buf;

	if (id < 0) {
		return;
	}

	cptr = _game->_colonies + id;
	fnt = gameFonts->getFont(FONTSIZE_MEDIUM);
	smallFnt = gameFonts->getFont(FONTSIZE_SMALLER);
	y = COLONY_LIST_FIRST_ROW + slot * COLONY_LIST_ROW_DIST;
	color = (int)slot == _curslot ? FONT_COLOR_COLONY_LIST_BRIGHT :
		FONT_COLOR_COLONY_LIST;
	colonyName(buf, _game, cptr);

	if (fnt->textWidth(buf.c_str()) > 86) {
		fnt = gameFonts->getFont(FONTSIZE_SMALL);
	}

	fnt->renderText(12, y + (COLONY_LIST_ROW_HEIGHT - fnt->height()) / 2,
		color, buf.c_str());
	smallFnt->renderText(513, y + 2, color,
		productName(_game, cptr->build_queue[0]));
	turns = _game->buildTime(id);

	if (cptr->bought_progress) {
		smallFnt->renderText(513, y + 13, color, "Bought");
	} else if (turns > 0) {
		buf.printf("%d turns", turns);
		smallFnt->renderText(513, y + 13, color, buf.c_str());
	}

	turns = _game->purchaseCost(id);

	if (turns > 0 && turns <= _game->_players[_activePlayer].BC) {
		_buyImg[slot]->draw(600, y - 2, 1);
	}
}

void ColoniesListView::redrawInfo(void) {
	static const unsigned climates[] = {ESTR_CLIMATE_TOXIC,
		ESTR_CLIMATE_RADIATED, ESTR_CLIMATE_BARREN,
		ESTR_CLIMATE_DESERT, ESTR_CLIMATE_TUNDRA, ESTR_CLIMATE_OCEAN,
		ESTR_CLIMATE_SWAMP, ESTR_CLIMATE_ARID, ESTR_CLIMATE_TERRAN,
		ESTR_CLIMATE_GAIA};
	static const unsigned minerals[] = {ESTR_LMINERALS_ULTRA_POOR,
		ESTR_LMINERALS_POOR, ESTR_LMINERALS_ABUNDANT,
		ESTR_LMINERALS_RICH, ESTR_LMINERALS_ULTRA_RICH};
	unsigned i, h;
	int growth = 0, id = slotColony(_curslot);
	const Player *pptr = _game->_players + _activePlayer;
	const Colony *cptr;
	const Planet *planet;
	Font *fnt = gameFonts->getFont(FONTSIZE_SMALL);
	Font *smallFnt = gameFonts->getFont(FONTSIZE_SMALLER);
	const unsigned color = FONT_COLOR_COLONY_LIST;
	StringBuffer buf;
	const struct {
		const char *title;
		int value;
	} budget[] = {
		{"Reserve:", pptr->BC},
		{"Income:", pptr->surplusBC},
		{"Population:", pptr->totalPop},
		{"Freighters:", pptr->surplusFreighters},
		{"Food:", pptr->surplusFood},
		{"Research:", pptr->researchProduced}
	};

	h = 14;

	for (i = 0; i < 6; i++) {
		fnt->renderText(518, 353 + i * h, color, budget[i].title);
		buf.printf(i == 1 || i == 4 ? "%+d" : "%d", budget[i].value);
		fnt->renderText(624 - fnt->textWidth(buf.c_str()),
			353 + i * h, color, buf.c_str());
	}

	if (id < 0) {
		return;
	}

	cptr = _game->_colonies + id;
	planet = _game->_planets + cptr->planet;
	h = smallFnt->height() + 5;
	smallFnt->renderText(12, 354, color,
		gameLang->estrings(climates[cptr->climate]));
	smallFnt->renderText(12, 354 + h, color,
		gameLang->estrings(minerals[planet->minerals]));
	buf.printf("Population %d/%u", cptr->population,
		_game->planetMaxPop(cptr->planet, _activePlayer));
	smallFnt->renderText(12, 354 + 2 * h, color, buf.c_str());

	for (i = 0; i < MAX_RACES; i++) {
		growth += cptr->pop_growth[i];
	}

	buf.printf("Growth %+dk", growth);
	smallFnt->renderText(12, 354 + 3 * h, color, buf.c_str());
	buf.printf("Morale %+d%%", 5 * cptr->morale);
	smallFnt->renderText(12, 354 + 4 * h, color, buf.c_str());

	h = 17;
	buf.printf("Food: %d produced, %d consumed", cptr->total_food,
		cptr->food_consumption);
	fnt->renderText(108, 356, color, buf.c_str());
	i = cptr->food_consumption - cptr->total_food;

	if ((int)i > 0) {
		buf.printf("Imported: %d, missing: %d", cptr->food_imported,
			(int)i - cptr->food_imported);
		fnt->renderText(108, 356 + h, color, buf.c_str());
	}

	buf.printf("Industry: %d, lost to pollution: %d", cptr->net_industry,
		cptr->pollution);
	fnt->renderText(108, 356 + 2 * h, color, buf.c_str());
	buf.printf("Research: %d", cptr->total_research);
	fnt->renderText(108, 356 + 3 * h, color, buf.c_str());
	buf.printf("Income: %d BC, maintenance: %d BC", cptr->total_revenue,
		cptr->upkeep);
	fnt->renderText(108, 356 + 4 * h, color, buf.c_str());

	if (_game->purchaseCost(id) > 0) {
		buf.printf("Purchase: %d BC", _game->purchaseCost(id));
		fnt->centerText(443, 356, color, buf.c_str());
	}
}

void ColoniesListView::redraw(unsigned curtick) {
	unsigned i, spacing;
	const Image *img;

	gameScreen->clear();
	_bg->draw(0, 0);

	for (i = 0; i < COLONY_LIST_ROWS; i++) {
		redrawSlot(i);
	}

	redrawInfo();
	gameAssets->getImage(COLONYLIST_ARCHIVE, ASSET_COLONYLIST_SORT + _sort,
		_bg->palette())->draw(sortButtonX[_sort], 446, 1);
	redrawWidgets(0, 0, curtick);

	if (_held) {
		const Colony *cptr = _game->_colonies + _heldColony;
		const ColonistPickerWidget *picker = _pickers[0][_heldJob];

		for (i = 0, spacing = 12; _held[i] >= 0; i++) {
			img = (const Image*)picker->raceSprite(
				cptr->colonists + _held[i]);
			img->draw(_mouseX + 4 + i * spacing, _mouseY + 4);
		}
	}

	redrawWindows(curtick);
}

void ColoniesListView::handleMouseMove(int x, int y, unsigned buttons) {
	_mouseX = x;
	_mouseY = y;
	GuiView::handleMouseMove(x, y, buttons);
}

void ColoniesListView::handleMouseWheel(int x, int y, int delta) {
	clickScroll(x, y, delta > 0 ? -1 : 1);
}

void ColoniesListView::clickJob(int x, int y, int arg) {
	int *ptr, slot = arg / COLONY_JOB_COUNT, job = arg % COLONY_JOB_COUNT;
	int id = slotColony(slot);
	Colony *cptr;

	if (_held) {
		if (id != _heldColony) {
			new MessageBoxWindow(this, "Colonists cannot be moved "
				"to another colony yet.");
			dropColonists(-1);
		} else if (job == FARMER &&
			!_game->_colonies[id].food_per_farmer) {
			dropColonists(-1);
		} else {
			dropColonists(job);
		}

		return;
	}

	if (id < 0) {
		return;
	}

	_held = _pickers[slot][job]->pickColonists(x);

	if (!_held) {
		return;
	}

	_heldColony = id;
	_heldJob = job;
	cptr = _game->_colonies + id;

	for (ptr = _held; *ptr >= 0; ptr++) {
		cptr->colonists[*ptr].flags &= ~ColonistFlags::WORKING;
	}

	updatePickers();
}

void ColoniesListView::cancelJob(int x, int y, int arg) {
	dropColonists(-1);
}

void ColoniesListView::highlightSlot(int x, int y, int arg) {
	if (slotColony(arg) >= 0) {
		_curslot = arg;
	}
}

void ColoniesListView::clickProduction(int x, int y, int arg) {
	int id = slotColony(arg);

	dropColonists(-1);

	if (id >= 0) {
		gui_stack->push(new BuildQueueView(_game, id));
	}
}

void ColoniesListView::clickBuy(int x, int y, int arg) {
	int price, id = slotColony(arg);
	StringBuffer buf;
	ConfirmationWindow *w;

	dropColonists(-1);

	if (id < 0) {
		return;
	}

	price = _game->purchaseCost(id);

	if (price <= 0 || price > _game->_players[_activePlayer].BC) {
		return;
	}

	_purchase = id;
	buf.printf("Spend %d BC to finish %s next turn?", price,
		productName(_game, _game->_colonies[id].build_queue[0]));
	w = new ConfirmationWindow(this, buf.c_str());
	w->setYesCallback(GuiMethod(*this, &ColoniesListView::confirmBuy));
}

void ColoniesListView::confirmBuy(int x, int y, int arg) {
	if (_purchase >= 0) {
		_game->purchaseProduction(_purchase);
	}

	_purchase = -1;
}

void ColoniesListView::clickSort(int x, int y, int arg) {
	dropColonists(-1);
	_sort = arg;
	updateList();
}

void ColoniesListView::clickScroll(int x, int y, int arg) {
	dropColonists(-1);

	if (arg < 0 && _scroll > 0) {
		_scroll--;
	} else if (arg > 0 && _scroll + COLONY_LIST_ROWS < _colonyCount) {
		_scroll++;
	}

	updatePickers();
}

void ColoniesListView::clickReturn(int x, int y, int arg) {
	dropColonists(-1);
	exitView();
}

BuildQueueView::BuildQueueView(GameState *game, unsigned colony) :
	_game(game), _colony(colony), _leftCount(0), _rightCount(0),
	_curLeft(-1), _curRight(-1), _curQueue(-1), _moving(-1),
	_oldAutobuild(0) {

	unsigned i, j;
	int item, y;
	const Colony *cptr = _game->_colonies + _colony;
	BuildOption tmp;

	_bg = gameAssets->getImage(BUILDQUEUE_ARCHIVE, ASSET_BUILDQUEUE_BG);
	_autobuildImg = gameAssets->getImage(BUILDQUEUE_ARCHIVE,
		ASSET_BUILDQUEUE_AUTOBUILD, _bg->palette());
	_oldAutobuild = cptr->autobuild;

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		item = cptr->build_queue[i];
		_oldQueue[i] = item;

		if (item <= PRODUCT_SHIP_BASE &&
			item > PRODUCT_SHIP_BASE - _game->_shipCount) {
			_oldShips[i] = _game->_ships[PRODUCT_SHIP_BASE - item];
		}
	}

	addOption(_left, &_leftCount, PRODUCT_TRADE_GOODS, 0, 0, 0);
	addOption(_left, &_leftCount, PRODUCT_HOUSING, 0, 0, 0);

	for (i = 1; i < MAX_BUILDINGS; i++) {
		if (i != BUILDING_COLONY_BASE && _game->canBuild(_colony, i)) {
			addOption(_left, &_leftCount, i, 0, 0, 0);
		}
	}

	// Sort buildings alphabetically
	for (i = 3; i < _leftCount; i++) {
		tmp = _left[i];

		for (j = i; j > 2 && strcmp(optionName(_left + j - 1),
			optionName(&tmp)) > 0; j--) {
			_left[j] = _left[j - 1];
		}

		_left[j] = tmp;
	}

	for (i = 0; i < _leftCount; i++) {
		_left[i].y = BUILD_LIST_FIRST_ROW + i * BUILD_LIST_ROW_DIST;
	}

	y = BUILD_LIST_FIRST_ROW;

	if (_game->canBuild(_colony, BUILDING_COLONY_BASE)) {
		addOption(_right, &_rightCount, BUILDING_COLONY_BASE, 0, 0, y);
		y += BUILD_LIST_ROW_DIST;
	}

	if (_game->canBuild(_colony, PRODUCT_FREIGHTERS)) {
		addOption(_right, &_rightCount, PRODUCT_FREIGHTERS, 0, 0, y);
		y += BUILD_LIST_ROW_DIST;
	}

	static const unsigned types[] = {ShipType::COLONY_SHIP,
		ShipType::OUTPOST_SHIP, ShipType::TRANSPORT_SHIP};

	for (i = 0; i < 3; i++) {
		if (_game->canBuildShip(_colony, types[i], 0)) {
			addOption(_right, &_rightCount, 0, types[i], 0, y);
			y += BUILD_LIST_ROW_DIST;
		}
	}

	y += BUILD_LIST_ROW_DIST;

	for (i = 0; i < MAX_PLAYER_BLUEPRINTS; i++) {
		if (_game->canBuildShip(_colony, ShipType::COMBAT_SHIP, i)) {
			addOption(_right, &_rightCount, 0,
				ShipType::COMBAT_SHIP, i, y);
			y += BUILD_LIST_ROW_DIST;
		}
	}

	y += BUILD_LIST_ROW_DIST;
	addOption(_right, &_rightCount, PRODUCT_SPY, 0, 0, y);
	initWidgets();
}

void BuildQueueView::initWidgets(void) {
	unsigned i;
	const uint8_t *pal = _bg->palette();
	Widget *w;

	for (i = 0; i < _leftCount &&
		_left[i].y + BUILD_LIST_ROW_DIST < 470; i++) {
		w = createWidget(BUILD_LIST_LEFT, _left[i].y - 3, 176,
			BUILD_LIST_ROW_DIST);
		w->setMouseOverCallback(GuiMethod(*this,
			&BuildQueueView::highlightLeft, i));
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&BuildQueueView::clickLeft, i));
	}

	for (i = 0; i < _rightCount; i++) {
		w = createWidget(BUILD_LIST_RIGHT, _right[i].y - 3, 140,
			BUILD_LIST_ROW_DIST);
		w->setMouseOverCallback(GuiMethod(*this,
			&BuildQueueView::highlightRight, i));
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&BuildQueueView::clickRight, i));
	}

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		w = createWidget(207, BUILD_QUEUE_FIRST_ROW +
			i * BUILD_QUEUE_ROW_DIST, 252, BUILD_QUEUE_ROW_DIST);
		w->setMouseOverCallback(GuiMethod(*this,
			&BuildQueueView::highlightQueue, i));
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&BuildQueueView::clickQueue, i));
	}

	w = createWidget(491, 341, 134, 22);
	w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
		&BuildQueueView::clickAutobuild));
	w = createWidget(494, 446, BUILDQUEUE_ARCHIVE, ASSET_BUILDQUEUE_CANCEL,
		pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
		&BuildQueueView::clickCancel));
	w = createWidget(560, 446, BUILDQUEUE_ARCHIVE, ASSET_BUILDQUEUE_OK,
		pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
		&BuildQueueView::clickOK));
}

void BuildQueueView::addOption(BuildOption *list, unsigned *count, int product,
	unsigned type, unsigned blueprint, int y) {

	BuildOption *ptr = list + *count;

	if (*count >= MAX_BUILD_OPTIONS) {
		return;
	}

	ptr->product = product;
	ptr->shipType = type;
	ptr->blueprint = blueprint;
	ptr->y = y;
	(*count)++;
}

const char *BuildQueueView::optionName(const BuildOption *opt) const {
	const Colony *cptr = _game->_colonies + _colony;

	if (opt->product) {
		return productName(_game, opt->product);
	}

	switch (opt->shipType) {
	case ShipType::COLONY_SHIP:
		return "Colony Ship";

	case ShipType::OUTPOST_SHIP:
		return "Outpost Ship";

	case ShipType::TRANSPORT_SHIP:
		return "Transport Ship";
	}

	return _game->_players[cptr->owner].blueprints[opt->blueprint].name;
}

void BuildQueueView::drawList(const BuildOption *list, unsigned count, int x,
	int selected) {

	unsigned i, color;
	Font *fnt = gameFonts->getFont(FONTSIZE_MEDIUM);
	const Colony *cptr = _game->_colonies + _colony;

	for (i = 0; i < count && list[i].y + BUILD_LIST_ROW_DIST < 470; i++) {
		color = FONT_COLOR_COLONY_LIST;

		if ((int)i == selected || (list[i].product &&
			cptr->queuePosition(list[i].product) >= 0)) {
			color = FONT_COLOR_COLONY_LIST_BRIGHT;
		}

		fnt->renderText(x, list[i].y, color, optionName(list + i));
	}
}

void BuildQueueView::drawInfo(void) {
	int cost, speed, maintenance = 0, product = 0;
	const Colony *cptr = _game->_colonies + _colony;
	const BuildOption *opt = NULL;
	const char *name;
	Font *fnt = gameFonts->getFont(FONTSIZE_MEDIUM);
	Font *smallFnt = gameFonts->getFont(FONTSIZE_SMALL);
	const unsigned color = FONT_COLOR_COLONY_LIST_BRIGHT;
	StringBuffer buf;

	if (_curLeft >= 0) {
		opt = _left + _curLeft;
	} else if (_curRight >= 0) {
		opt = _right + _curRight;
	}

	if (opt) {
		product = opt->product;
		name = optionName(opt);
		cost = product ? _game->buildCost(_colony, product) :
			_game->shipBuildCost(cptr->owner, opt->shipType,
			opt->blueprint);
	} else {
		if (_curQueue < 0 ||
			cptr->build_queue[_curQueue] == PRODUCT_NONE) {
			return;
		}

		product = cptr->build_queue[_curQueue];
		name = productName(_game, product);
		cost = _game->buildCost(_colony, product);
	}

	fnt->renderText(306, 20, color, name);

	if (!cost) {
		return;
	}

	buf.printf("Cost: %d", cost);
	smallFnt->renderText(306, 44, color, buf.c_str());
	maintenance = product > 0 ? buildingMaintenance(product) : 0;
	speed = cptr->net_industry - cptr->industry_consumption;

	if (speed > 0) {
		buf.printf("Build time: %d turns", (cost + speed - 1) / speed);
	} else {
		buf.printf("No industry");
	}

	smallFnt->renderText(306, 58, color, buf.c_str());

	if (maintenance) {
		buf.printf("Maintenance: %d BC", maintenance);
		smallFnt->renderText(306, 72, color, buf.c_str());
	}

	if (!opt && !_curQueue) {
		buf.printf("Progress: %d", cptr->build_progress);
		smallFnt->renderText(306, 86, color, buf.c_str());
	}
}

void BuildQueueView::redraw(unsigned curtick) {
	unsigned i;
	const Colony *cptr = _game->_colonies + _colony;
	Font *fnt = gameFonts->getFont(FONTSIZE_MEDIUM);
	StringBuffer buf, name;

	gameScreen->clear();
	gameScreen->fillRect(8, 8, 624, 464, 0x10, 0x10, 0x28);
	_bg->draw(0, 0);
	drawList(_left, _leftCount, BUILD_LIST_LEFT, _curLeft);
	drawList(_right, _rightCount, BUILD_LIST_RIGHT, _curRight);
	drawInfo();
	colonyName(name, _game, cptr);
	buf.printf("Build List for %s", name.c_str());
	fnt->centerText(332, 310, FONT_COLOR_COLONY_LIST_BRIGHT, buf.c_str());

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		if (cptr->build_queue[i] == PRODUCT_NONE) {
			break;
		}

		fnt->centerText(332, BUILD_QUEUE_FIRST_ROW + 4 +
			i * BUILD_QUEUE_ROW_DIST, (int)i == _moving ?
			FONT_COLOR_COLONY_LIST_BRIGHT : FONT_COLOR_COLONY_LIST,
			productName(_game, cptr->build_queue[i]));
	}

	if (cptr->autobuild) {
		_autobuildImg->draw(491, 341, 1);
	}

	redrawWidgets(0, 0, curtick);
	redrawWindows(curtick);
}

void BuildQueueView::highlightLeft(int x, int y, int arg) {
	_curLeft = arg;
	_curRight = _curQueue = -1;
}

void BuildQueueView::highlightRight(int x, int y, int arg) {
	_curRight = arg;
	_curLeft = _curQueue = -1;
}

void BuildQueueView::highlightQueue(int x, int y, int arg) {
	_curQueue = arg;
	_curLeft = _curRight = -1;
}

void BuildQueueView::clickLeft(int x, int y, int arg) {
	int pos = _game->_colonies[_colony].queuePosition(_left[arg].product);

	_moving = -1;

	// Clicking a queued building again removes it
	if (pos >= 0) {
		_game->unqueueProduct(_colony, pos);
	} else {
		_game->queueProduct(_colony, _left[arg].product);
	}
}

void BuildQueueView::clickRight(int x, int y, int arg) {
	const BuildOption *opt = _right + arg;

	_moving = -1;

	if (opt->product) {
		_game->queueProduct(_colony, opt->product);
	} else {
		_game->queueShip(_colony, opt->shipType, opt->blueprint);
	}
}

void BuildQueueView::clickQueue(int x, int y, int arg) {
	Colony *cptr = _game->_colonies + _colony;
	int length = _game->queueLength(_colony);

	if (_moving < 0) {
		_moving = arg < length ? arg : -1;
		return;
	}

	if (_moving == arg) {
		_game->unqueueProduct(_colony, arg);
	} else if (arg < length) {
		_game->moveProduct(_colony, _moving, arg);
	}

	_moving = -1;
	_game->updateEconomy(cptr->owner);
}

void BuildQueueView::clickAutobuild(int x, int y, int arg) {
	Colony *cptr = _game->_colonies + _colony;

	cptr->autobuild = !cptr->autobuild;
}

void BuildQueueView::clickCancel(int x, int y, int arg) {
	unsigned i;
	int item;
	Colony *cptr = _game->_colonies + _colony;

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		item = cptr->build_queue[i];

		if (item <= PRODUCT_SHIP_BASE &&
			item > PRODUCT_SHIP_BASE - _game->_shipCount) {
			_game->_ships[PRODUCT_SHIP_BASE - item].status =
				ShipState::Destroyed;
		}
	}

	for (i = 0; i < MAX_BUILD_QUEUE; i++) {
		item = _oldQueue[i];
		cptr->build_queue[i] = item;

		if (item <= PRODUCT_SHIP_BASE &&
			item > PRODUCT_SHIP_BASE - _game->_shipCount) {
			_game->_ships[PRODUCT_SHIP_BASE - item] = _oldShips[i];
		}
	}

	cptr->autobuild = _oldAutobuild;
	_game->updateEconomy(cptr->owner);
	exitView();
}

void BuildQueueView::clickOK(int x, int y, int arg) {
	exitView();
}

TaxRateWindow::TaxRateWindow(GuiView *parent, GameState *game,
	unsigned activePlayer) : GuiWindow(parent, WINDOW_MODAL), _game(game),
	_activePlayer(activePlayer) {

	unsigned i;
	Widget *w;

	_width = TAX_WINDOW_WIDTH;
	_height = TAX_WINDOW_HEIGHT;
	_x = 170;
	_y = 140;

	for (i = 0; i < TAX_WINDOW_ROWS; i++) {
		w = createWidget(8, 32 + i * 23, _width - 16, 22);
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&TaxRateWindow::clickRate, 10 * i));
	}
}

void TaxRateWindow::redraw(unsigned curtick) {
	unsigned i, color;
	Font *fnt = gameFonts->getFont(FONTSIZE_MEDIUM);
	StringBuffer buf;

	gameScreen->fillRect(_x, _y, _width, _height, 0, 0, 0);
	drawFrame(_x, _y, _width, _height, taxFrame);
	fnt->centerText(_x + _width / 2, _y + 10,
		FONT_COLOR_COLONY_LIST_BRIGHT, "Set Tax Rate");

	for (i = 0; i < TAX_WINDOW_ROWS; i++) {
		color = _game->_players[_activePlayer].taxRate == 10 * i ?
			FONT_COLOR_COLONY_LIST_BRIGHT : FONT_COLOR_COLONY_LIST;
		buf.printf("%u%%", 10 * i);
		fnt->centerText(_x + _width / 2, _y + 36 + i * 23, color,
			buf.c_str());
	}

	redrawWidgets(_x, _y, curtick);
}

void TaxRateWindow::clickRate(int x, int y, int arg) {
	_game->_players[_activePlayer].taxRate = arg;
	_game->updateEconomy(_activePlayer);
	close();
}
