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

#ifndef COLONY_H_
#define COLONY_H_

#include "lbx.h"
#include "gui.h"
#include "gamestate.h"

#define MAX_COLONIST_GROUPS (MAX_RACES + MAX_PLAYERS)

class ColonistPickerWidget : public Widget {
private:
	ImageAsset _sprites[MAX_COLONIST_GROUPS];
	unsigned _spriteWidth, _job, _groupOffsets[MAX_COLONIST_GROUPS];
	unsigned _colonistCount, _colonistIndex[MAX_POPULATION];
	const Colony *_colony;
	Mutex _mutex;

protected:
	unsigned spriteSpacing(unsigned count) const;

public:
	ColonistPickerWidget(unsigned x, unsigned y, unsigned width,
		unsigned height, const Colony *cptr, unsigned job,
		const Player *players, unsigned playerCount);

	// refresh colonist index after colony changes
	void update(void);

	void setColony(const Colony *cptr);

	// returns freshly allocated array of colonist IDs or NULL
	// colonist array is terminated by negative value
	// caller must change their presence flag to 0 and call update()
	int *pickColonists(int x) const;

	// return sprite for _colony->colonists[colonist_id]
	const ImageAsset &getSprite(unsigned colonist_id) const;

	const ImageAsset &raceSprite(const Colonist *colonist) const;

	void redraw(int x, int y, unsigned curtick);
};

#define COLONY_LIST_ROWS 10
#define COLONY_JOB_COUNT 3
#define COLONY_SORT_COUNT 7
#define MAX_BUILD_OPTIONS 64

class ColoniesListView : public GuiView {
private:
	GameState *_game;
	ImageAsset _bg, _buyImg[COLONY_LIST_ROWS];
	ColonistPickerWidget *_pickers[COLONY_LIST_ROWS][COLONY_JOB_COUNT];
	unsigned _activePlayer, _colonyCount, _colonies[MAX_COLONIES];
	unsigned _scroll, _sort;
	int _curslot, _mouseX, _mouseY, _purchase;
	// Colonists currently held by mouse cursor
	int *_held, _heldColony, _heldJob;

	void initWidgets(void);

protected:
	int slotColony(int slot) const;
	void updateList(void);
	void updatePickers(void);
	void dropColonists(int job);
	void redrawSlot(unsigned slot);
	void redrawInfo(void);

public:
	ColoniesListView(GameState *game, unsigned activePlayer);
	~ColoniesListView(void);

	void open(void);
	void redraw(unsigned curtick);

	void handleMouseMove(int x, int y, unsigned buttons);
	void handleMouseWheel(int x, int y, int delta);

	// Job callback argument is (slot * COLONY_JOB_COUNT + job)
	void clickJob(int x, int y, int arg);
	void cancelJob(int x, int y, int arg);
	void highlightSlot(int x, int y, int arg);
	void clickProduction(int x, int y, int arg);
	void clickBuy(int x, int y, int arg);
	void confirmBuy(int x, int y, int arg);
	void clickSort(int x, int y, int arg);
	void clickScroll(int x, int y, int arg);
	void clickReturn(int x, int y, int arg);
};

class BuildQueueView : public GuiView {
private:
	struct BuildOption {
		int product;	// 0 = ship
		unsigned shipType, blueprint;
		int y;
	};

	GameState *_game;
	ImageAsset _bg, _autobuildImg;
	unsigned _colony, _leftCount, _rightCount;
	BuildOption _left[MAX_BUILD_OPTIONS], _right[MAX_BUILD_OPTIONS];
	int _curLeft, _curRight, _curQueue, _moving;

	// Data for restoring the original build queue
	int _oldQueue[MAX_BUILD_QUEUE], _oldAutobuild;
	Ship _oldShips[MAX_BUILD_QUEUE];

	void initWidgets(void);

protected:
	void addOption(BuildOption *list, unsigned *count, int product,
		unsigned type, unsigned blueprint, int y);
	const char *optionName(const BuildOption *opt) const;
	void drawList(const BuildOption *list, unsigned count, int x,
		int selected);
	void drawInfo(void);

public:
	BuildQueueView(GameState *game, unsigned colony);

	void redraw(unsigned curtick);

	void highlightLeft(int x, int y, int arg);
	void highlightRight(int x, int y, int arg);
	void highlightQueue(int x, int y, int arg);
	void clickLeft(int x, int y, int arg);
	void clickRight(int x, int y, int arg);
	void clickQueue(int x, int y, int arg);
	void clickAutobuild(int x, int y, int arg);
	void clickCancel(int x, int y, int arg);
	void clickOK(int x, int y, int arg);
};

class TaxRateWindow : public GuiWindow {
private:
	GameState *_game;
	unsigned _activePlayer;

public:
	TaxRateWindow(GuiView *parent, GameState *game, unsigned activePlayer);

	void redraw(unsigned curtick);
	void clickRate(int x, int y, int arg);
};

// Name of building, ship or other product in build queue
const char *productName(const GameState *game, int product);

#endif
