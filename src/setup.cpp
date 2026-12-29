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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "screen.h"
#include "lang.h"
#include "galaxy.h"
#include "setup.h"

#define SETUP_ARCHIVE "raceopt.lbx"
#define ASSET_SETUP_BACKGROUND 0

#define NEWGAME_ARCHIVE "newgame.lbx"
#define ASSET_NEWGAME_AGE_ICONS 1
#define ASSET_NEWGAME_DIFFICULTY_ICONS 4
#define ASSET_NEWGAME_SIZE_ICONS 9
#define ASSET_NEWGAME_PLAYERS_ICONS 13
#define ASSET_NEWGAME_TECH_ICONS 20
#define ASSET_NEWGAME_TACTICAL 23
#define ASSET_NEWGAME_EVENTS 24
#define ASSET_NEWGAME_ANTARANS 25
#define ASSET_NEWGAME_CANCEL 26
#define ASSET_NEWGAME_ACCEPT 27
#define ASSET_NEWGAME_PANEL 28

#define RACESEL_ARCHIVE "racesel.lbx"
#define ASSET_RACESEL_FRAME 0
#define ASSET_RACESEL_BUTTONS 1
#define ASSET_RACESEL_PORTRAITS 15
#define ASSET_RACESEL_BANNER_PANEL 32
#define ASSET_RACESEL_TITLE 33
#define ASSET_RACESEL_BANNERS 34

#define SETUP_ICON_SIZE 65
#define SETUP_PANEL_X 15
#define SETUP_PANEL_Y 5

#define RACE_BUTTON_WIDTH 123
#define RACE_BUTTON_HEIGHT 45
#define RACE_ROWS 7
#define BANNER_WIDTH 86
#define BANNER_HEIGHT 95
#define BANNER_COLUMNS 4

enum SetupOption {
	SETUP_DIFFICULTY,
	SETUP_GALAXY_SIZE,
	SETUP_GALAXY_AGE,
	SETUP_PLAYERS,
	SETUP_TECH_LEVEL
};

static const unsigned optionPos[SETUP_OPTION_COUNT][2] = {
	{136, 124}, {291, 124}, {446, 124}, {136, 264}, {291, 264}
};

static const unsigned difficultyNames[DIFFICULTY_COUNT] = {
	ESTR_DIFFICULTY_TUTOR, ESTR_DIFFICULTY_EASY, ESTR_AVERAGE,
	ESTR_DIFFICULTY_HARD, ESTR_DIFFICULTY_IMPOSSIBLE
};

static const unsigned sizeNames[GALAXY_SIZE_COUNT] = {
	ESTR_PLANET_SIZE_SMALL, ESTR_PLANET_SIZE_MEDIUM,
	ESTR_PLANET_SIZE_LARGE, ESTR_PLANET_SIZE_HUGE
};

static const unsigned ageNames[GALAXY_AGE_COUNT] = {
	ESTR_GALAXY_MINERAL_RICH, ESTR_AVERAGE, ESTR_GALAXY_ORGANIC_RICH
};

static const unsigned playersNames[MAX_PLAYERS - 1] = {
	ESTR_2_PLAYERS, ESTR_3_PLAYERS, ESTR_4_PLAYERS, ESTR_5_PLAYERS,
	ESTR_6_PLAYERS, ESTR_7_PLAYERS, ESTR_8_PLAYERS
};

static const unsigned bannerColumns[BANNER_COLUMNS] = {96, 220, 344, 467};

NewGameView::NewGameView(void) : _tactical(NULL), _events(NULL),
	_antarans(NULL) {

	unsigned i;
	const uint8_t *pal;

	_background = gameAssets->getImage(SETUP_ARCHIVE,
		ASSET_SETUP_BACKGROUND);
	pal = _background->palette();

	for (i = 0; i < GALAXY_AGE_COUNT; i++) {
		_age[i] = gameAssets->getImage(NEWGAME_ARCHIVE,
			ASSET_NEWGAME_AGE_ICONS + i, pal);
	}

	// Upper half of the palette is stored only in galaxy age icons
	pal = _age[0]->palette();
	_panel = gameAssets->getImage(NEWGAME_ARCHIVE, ASSET_NEWGAME_PANEL,
		pal);

	for (i = 0; i < DIFFICULTY_COUNT; i++) {
		_difficulty[i] = gameAssets->getImage(NEWGAME_ARCHIVE,
			ASSET_NEWGAME_DIFFICULTY_ICONS + i, pal);
	}

	for (i = 0; i < GALAXY_SIZE_COUNT; i++) {
		_size[i] = gameAssets->getImage(NEWGAME_ARCHIVE,
			ASSET_NEWGAME_SIZE_ICONS + i, pal);
	}

	for (i = 0; i < MAX_PLAYERS - 1; i++) {
		_players[i] = gameAssets->getImage(NEWGAME_ARCHIVE,
			ASSET_NEWGAME_PLAYERS_ICONS + i, pal);
	}

	for (i = 0; i < TECHLEVEL_COUNT; i++) {
		_techLevel[i] = gameAssets->getImage(NEWGAME_ARCHIVE,
			ASSET_NEWGAME_TECH_ICONS + i, pal);
	}

	initWidgets();
}

NewGameView::~NewGameView(void) {

}

void NewGameView::initWidgets(void) {
	unsigned i;
	Widget *w;
	const uint8_t *pal = _panel->palette();

	for (i = 0; i < SETUP_OPTION_COUNT; i++) {
		// Option icon and the label below
		w = createWidget(optionPos[i][0] - 20, optionPos[i][1] - 5,
			SETUP_ICON_SIZE + 40, SETUP_ICON_SIZE + 45);
		w->setMouseUpCallback(MBUTTON_LEFT,
			GuiMethod(*this, &NewGameView::nextValue, i));
		w->setMouseUpCallback(MBUTTON_RIGHT,
			GuiMethod(*this, &NewGameView::prevValue, i));
	}

	_tactical = new ToggleWidget(395, 264, 144, 32, NEWGAME_ARCHIVE,
		ASSET_NEWGAME_TACTICAL, pal, 0, 1, !_settings.strategicCombat);
	addWidget(_tactical);
	_events = new ToggleWidget(395, 300, 144, 30, NEWGAME_ARCHIVE,
		ASSET_NEWGAME_EVENTS, pal, 0, 1, _settings.randomEvents);
	addWidget(_events);
	_antarans = new ToggleWidget(395, 335, 144, 31, NEWGAME_ARCHIVE,
		ASSET_NEWGAME_ANTARANS, pal, 0, 1, _settings.antarans);
	addWidget(_antarans);

	w = createWidget(115, 391, 95, 22);
	w->setIdleSprite(NEWGAME_ARCHIVE, ASSET_NEWGAME_CANCEL, pal, 0);
	w->setMouseOverSprite(NEWGAME_ARCHIVE, ASSET_NEWGAME_CANCEL, pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT,
		GuiMethod(*this, &NewGameView::clickCancel));

	w = createWidget(433, 392, 95, 23);
	w->setIdleSprite(NEWGAME_ARCHIVE, ASSET_NEWGAME_ACCEPT, pal, 0);
	w->setMouseOverSprite(NEWGAME_ARCHIVE, ASSET_NEWGAME_ACCEPT, pal, 1);
	w->setMouseUpCallback(MBUTTON_LEFT,
		GuiMethod(*this, &NewGameView::clickAccept));
}

void NewGameView::changeOption(unsigned option, int diff) {
	uint8_t *value;
	unsigned count, base = 0;

	switch (option) {
	case SETUP_DIFFICULTY:
		value = &_settings.difficulty;
		count = DIFFICULTY_COUNT;
		break;

	case SETUP_GALAXY_SIZE:
		value = &_settings.galaxySize;
		count = GALAXY_SIZE_COUNT;
		break;

	case SETUP_GALAXY_AGE:
		value = &_settings.galaxyAge;
		count = GALAXY_AGE_COUNT;
		break;

	case SETUP_PLAYERS:
		value = &_settings.playerCount;
		count = MAX_PLAYERS - 1;
		base = 2;
		break;

	case SETUP_TECH_LEVEL:
		value = &_settings.techLevel;
		count = TECHLEVEL_COUNT;
		break;

	default:
		throw std::out_of_range("Invalid game option");
	}

	*value = base + (*value - base + count + diff) % count;
}

void NewGameView::redraw(unsigned curtick) {
	unsigned i;
	Font *fnt;
	const Image *icons[SETUP_OPTION_COUNT] = {
		(const Image*)_difficulty[_settings.difficulty],
		(const Image*)_size[_settings.galaxySize],
		(const Image*)_age[_settings.galaxyAge],
		(const Image*)_players[_settings.playerCount - 2],
		(const Image*)_techLevel[_settings.techLevel]
	};
	const char *labels[SETUP_OPTION_COUNT] = {
		gameLang->estrings(difficultyNames[_settings.difficulty]),
		gameLang->estrings(sizeNames[_settings.galaxySize]),
		gameLang->estrings(ageNames[_settings.galaxyAge]),
		gameLang->estrings(playersNames[_settings.playerCount - 2]),
		NULL
	};

	switch (_settings.techLevel) {
	case TECHLEVEL_PREWARP:
		labels[SETUP_TECH_LEVEL] = gameLang->estrings(ESTR_PRE_WARP);
		break;

	case TECHLEVEL_AVERAGE:
		labels[SETUP_TECH_LEVEL] = gameLang->estrings(ESTR_AVERAGE);
		break;

	default:
		labels[SETUP_TECH_LEVEL] = "Post Warp";
		break;
	}

	_background->draw(0, 0);
	_panel->draw(SETUP_PANEL_X, SETUP_PANEL_Y);
	fnt = gameFonts->getFont(FONTSIZE_MEDIUM);

	for (i = 0; i < SETUP_OPTION_COUNT; i++) {
		icons[i]->draw(optionPos[i][0], optionPos[i][1]);
		fnt->centerText(optionPos[i][0] + SETUP_ICON_SIZE / 2,
			optionPos[i][1] + (i < SETUP_PLAYERS ? 89 : 94),
			FONT_COLOR_SETUP_VALUE,
			labels[i], OUTLINE_NONE, 2);
	}

	redrawWidgets(0, 0, curtick);
	redrawWindows(curtick);
}

int NewGameView::handleKey(unsigned key) {
	if (GuiView::handleKey(key)) {
		return 1;
	}

	if (key == GUIKEY_ESCAPE) {
		clickCancel(0, 0, 0);
	} else if (key == GUIKEY_ENTER) {
		clickAccept(0, 0, 0);
	}

	return 0;
}

void NewGameView::nextValue(int x, int y, int option) {
	changeOption(option, 1);
}

void NewGameView::prevValue(int x, int y, int option) {
	changeOption(option, -1);
}

void NewGameView::clickCancel(int x, int y, int arg) {
	exitView();
}

void NewGameView::clickAccept(int x, int y, int arg) {
	_settings.strategicCombat = !_tactical->value();
	_settings.randomEvents = !!_events->value();
	_settings.antarans = !!_antarans->value();
	gui_stack->push(new SelectRaceView(_settings));
}

SelectRaceView::SelectRaceView(const GameSettings &settings) :
	_settings(settings), _traits(NULL), _nameWindow(NULL), _race(0) {

	unsigned i;
	const uint8_t *pal;

	_background = gameAssets->getImage(SETUP_ARCHIVE,
		ASSET_SETUP_BACKGROUND);
	pal = _background->palette();

	for (i = 0; i < RACE_COUNT; i++) {
		_portraits[i] = gameAssets->getImage(RACESEL_ARCHIVE,
			ASSET_RACESEL_PORTRAITS + i, pal);
	}

	pal = _portraits[0]->palette();
	_frame = gameAssets->getImage(RACESEL_ARCHIVE, ASSET_RACESEL_FRAME,
		pal);
	_title = gameAssets->getImage(RACESEL_ARCHIVE, ASSET_RACESEL_TITLE,
		pal);
	initWidgets();
	highlightRace(0, 0, 0);
}

SelectRaceView::~SelectRaceView(void) {
	delete _traits;
}

void SelectRaceView::initWidgets(void) {
	unsigned i;
	Widget *w;
	const uint8_t *pal = _frame->palette();

	for (i = 0; i <= RACE_COUNT; i++) {
		w = createWidget(i < RACE_ROWS ? 351 : 477,
			90 + 48 * (i % RACE_ROWS), RACE_BUTTON_WIDTH,
			RACE_BUTTON_HEIGHT);
		w->setIdleSprite(RACESEL_ARCHIVE, ASSET_RACESEL_BUTTONS + i,
			pal, 0);
		w->setMouseOverSprite(RACESEL_ARCHIVE,
			ASSET_RACESEL_BUTTONS + i, pal, 1);

		if (i < RACE_COUNT) {
			w->setMouseOverCallback(GuiMethod(*this,
				&SelectRaceView::highlightRace, i));
			w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
				&SelectRaceView::clickRace, i));
		} else {
			w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
				&SelectRaceView::clickCustom));
		}
	}
}

void SelectRaceView::redraw(unsigned curtick) {
	_background->draw(0, 0);

	if (!_nameWindow) {
		_portraits[_race]->draw(54, 63);
		_frame->draw(48, 58);
		_title->draw(366, 52);
		_traits->redraw(49, 391, curtick);
		redrawWidgets(0, 0, curtick);
	}

	redrawWindows(curtick);
}

int SelectRaceView::handleKey(unsigned key) {
	if (GuiView::handleKey(key)) {
		return 1;
	}

	if (key == GUIKEY_ESCAPE) {
		exitView();
	}

	return 0;
}

void SelectRaceView::highlightRace(int x, int y, int race) {
	unsigned i, id, count = 0;
	int8_t traits[TRAITS_COUNT];
	StringBuffer buf;
	TextLayout *layout;

	loadRaceTraits(traits, race);

	for (i = 1; i < TRAITS_COUNT; i++) {
		if (!traits[i]) {
			continue;
		}

		id = i;

		if (i == TRAIT_RICH_HOMEWORLD && traits[i] < 0) {
			id = TRAIT_POOR_HOMEWORLD;
		}

		buf.append_printf("%s%s", count++ ? ", " : "",
			gameLang->raceInfo(id));

		if (i == TRAIT_FARMING || i == TRAIT_MONEY) {
			buf.append_printf(traits[i] % 2 ? "%+3.1f" : "%+2.0f",
				traits[i] / 2.0f);
		} else if (i == TRAIT_POPULATION) {
			buf.append_printf("%+d%%", traits[i]);
		} else if (i < TRAIT_LOW_G) {
			buf.append_printf("%+d", traits[i]);
		}
	}

	buf.append_printf("%s%s", count ? " and " : "",
		gameLang->estrings(ESTR_GOVERNMENT_NAMES +
		traits[TRAIT_GOVERNMENT]));

	layout = new TextLayout;

	try {
		layout->setFont(FONTSIZE_MEDIUM, FONT_COLOR_SETUP_TRAITS, 2);
		layout->appendText(buf.c_str(), 0, 0, 300);
	} catch (...) {
		delete layout;
		throw;
	}

	delete _traits;
	_traits = layout;
	_race = race;
}

void SelectRaceView::clickRace(int x, int y, int race) {
	highlightRace(x, y, race);
	_nameWindow = new NameWindow(this, "Enter Ruler Name",
		gameLang->racename(race * RULERS_PER_RACE +
		rand() % RULERS_PER_RACE), PLAYER_NAME_SIZE - 1);
	_nameWindow->setPosition(177, 125);
	_nameWindow->setAcceptCallback(GuiMethod(*this,
		&SelectRaceView::acceptName));
	_nameWindow->setCloseCallback(GuiMethod(*this,
		&SelectRaceView::closeName));
}

void SelectRaceView::clickCustom(int x, int y, int arg) {
	new MessageBoxWindow(this, "Custom races are not implemented yet.");
}

void SelectRaceView::acceptName(int x, int y, int arg) {
	gui_stack->push(new SelectBannerView(_settings, _race,
		_nameWindow->text()));
}

void SelectRaceView::closeName(int x, int y, int arg) {
	_nameWindow = NULL;
}

SelectBannerView::SelectBannerView(const GameSettings &settings,
	unsigned race, const char *ruler) : _settings(settings), _race(race) {

	snprintf(_ruler, sizeof(_ruler), "%s", ruler);
	_background = gameAssets->getImage(SETUP_ARCHIVE,
		ASSET_SETUP_BACKGROUND);
	_panel = gameAssets->getImage(RACESEL_ARCHIVE,
		ASSET_RACESEL_BANNER_PANEL, _background->palette());
	initWidgets();
}

SelectBannerView::~SelectBannerView(void) {

}

void SelectBannerView::initWidgets(void) {
	unsigned i;
	Widget *w;

	for (i = 0; i < MAX_PLAYERS; i++) {
		w = createWidget(bannerColumns[i % BANNER_COLUMNS],
			i < BANNER_COLUMNS ? 145 : 281, BANNER_WIDTH,
			BANNER_HEIGHT);
		w->setIdleSprite(RACESEL_ARCHIVE, ASSET_RACESEL_BANNERS +
			_race * MAX_PLAYERS + i, _panel->palette(), 0);
		w->setMouseUpCallback(MBUTTON_LEFT, GuiMethod(*this,
			&SelectBannerView::clickBanner, i));
	}
}

void SelectBannerView::redraw(unsigned curtick) {
	_background->draw(0, 0);
	_panel->draw(55, 67);
	redrawWidgets(0, 0, curtick);
	redrawWindows(curtick);
}

int SelectBannerView::handleKey(unsigned key) {
	if (GuiView::handleKey(key)) {
		return 1;
	}

	if (key == GUIKEY_ESCAPE) {
		exitView();
	}

	return 0;
}

void SelectBannerView::clickBanner(int x, int y, int color) {
	GameState *game = NULL;
	GalaxyView *view = NULL;

	try {
		game = new GameState;
		game->newGame(_settings, _race, color, _ruler);
		view = new GalaxyView(game);
		game = NULL;
		view->nameHomeStar();
	} catch (std::exception &e) {
		delete game;
		delete view;
		fprintf(stderr, "Error creating new game: %s\n", e.what());
		new ErrorWindow(this, "Could not create new game");
		return;
	}

	// Close the main menu or the previous game as well
	gui_stack->clear();
	gui_stack->push(view);
}
