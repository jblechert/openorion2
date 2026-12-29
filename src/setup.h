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

#ifndef SETUP_H_
#define SETUP_H_

#include "lbx.h"
#include "gui.h"
#include "gamestate.h"
#include "guimisc.h"

#define SETUP_OPTION_COUNT 5

// Galaxy settings
class NewGameView : public GuiView {
private:
	ImageAsset _background, _panel;
	ImageAsset _difficulty[DIFFICULTY_COUNT], _size[GALAXY_SIZE_COUNT];
	ImageAsset _age[GALAXY_AGE_COUNT], _players[MAX_PLAYERS - 1];
	ImageAsset _techLevel[TECHLEVEL_COUNT];
	ToggleWidget *_tactical, *_events, *_antarans;
	GameSettings _settings;

	void initWidgets(void);
	void changeOption(unsigned option, int diff);

public:
	NewGameView(void);
	~NewGameView(void);

	void redraw(unsigned curtick);
	int handleKey(unsigned key);

	void nextValue(int x, int y, int option);
	void prevValue(int x, int y, int option);
	void clickCancel(int x, int y, int arg);
	void clickAccept(int x, int y, int arg);
};

// Race and ruler name selection
class SelectRaceView : public GuiView {
private:
	ImageAsset _background, _frame, _title, _portraits[RACE_COUNT];
	GameSettings _settings;
	TextLayout *_traits;
	NameWindow *_nameWindow;
	unsigned _race;

	void initWidgets(void);

public:
	explicit SelectRaceView(const GameSettings &settings);
	~SelectRaceView(void);

	void redraw(unsigned curtick);
	int handleKey(unsigned key);

	void highlightRace(int x, int y, int race);
	void clickRace(int x, int y, int race);
	void clickCustom(int x, int y, int arg);
	void acceptName(int x, int y, int arg);
	void closeName(int x, int y, int arg);
};

// Banner selection, creates the game
class SelectBannerView : public GuiView {
private:
	ImageAsset _background, _panel;
	GameSettings _settings;
	unsigned _race;
	char _ruler[PLAYER_NAME_SIZE];

	void initWidgets(void);

public:
	SelectBannerView(const GameSettings &settings, unsigned race,
		const char *ruler);
	~SelectBannerView(void);

	void redraw(unsigned curtick);
	int handleKey(unsigned key);

	void clickBanner(int x, int y, int color);
};

#endif
