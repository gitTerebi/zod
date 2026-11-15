#include "zprefs.h"
#include "constants.h"	//#75: DEFAULT_MAX_UNITS_PER_TEAM + UNIT_LIMIT bounds

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>

using namespace std;

bool zod_classic_mouse = true;

//#73: remembered Options values. Defaults match the in-code defaults - full
//volume (SOUND_100 == 10, see enum sound_setting in zsdl.h) and normal speed.
int zod_volume_setting = 10;
int zod_music_volume = 10;
int zod_sfx_volume = 10;
int zod_voice_volume = 10;
double zod_game_speed = 1.0;

//#196: UI scale for menus + the resume bar. Default 2x (bigger is friendlier on
//both touch and modern high-res displays); auto-capped per menu so nothing clips.
double zod_menu_scale = 2.0;
int zod_upscale_mode = 1;
double zod_view_zoom = 1.0;

//bot AI difficulty - default NORMAL keeps the original behavior (opt-in)
int zod_bot_difficulty = BOT_DIFF_NORMAL;
const char *bot_difficulty_name[MAX_BOT_DIFFICULTY] = { "Easy", "Normal", "Hard", "Expert" };
int zod_max_units_per_team = DEFAULT_MAX_UNITS_PER_TEAM;	//#75

//#246: display name, persisted so multiplayer isn't "Player" vs "Player". Empty
//means unset (main fills it from the OS login on first run).
string zod_player_name = "";

//defined in zobject.cpp (the render-smoothing master toggle)
extern bool zod_render_smoothing;

static int clamp_tenths(int v)
{
	if(v < 0) return 0;
	if(v > 10) return 10;
	return v;
}

int ZPrefs_MusicVolume()
{
	return 80 * clamp_tenths(zod_volume_setting) * clamp_tenths(zod_music_volume) / 100;
}

int ZPrefs_SoundVolume(int base_volume, bool is_voice)
{
	return base_volume * clamp_tenths(zod_volume_setting) * clamp_tenths(is_voice ? zod_voice_volume : zod_sfx_volume) / 100;
}

static string prefs_path()
{
	const char *home = getenv("HOME");
	if(!home || !home[0]) home = getenv("USERPROFILE"); //Windows
	if(!home || !home[0]) return ".zod_prefs";          //last resort: cwd

	return string(home) + "/.zod_prefs";
}

void ZPrefs_Load()
{
	FILE *fp = fopen(prefs_path().c_str(), "r");

	if(fp)
	{
		char line[256];

		while(fgets(line, sizeof(line), fp))
		{
			char *eq = strchr(line, '=');
			if(!eq) continue;
			*eq = 0;

			const char *key = line;
			bool value = (eq[1] == '1');

			if(!strcmp(key, "classic_mouse")) zod_classic_mouse = value;
			else if(!strcmp(key, "render_smoothing")) zod_render_smoothing = value;
			else if(!strcmp(key, "volume_tenths")) zod_volume_setting = atoi(eq + 1);
			else if(!strcmp(key, "music_tenths")) zod_music_volume = clamp_tenths(atoi(eq + 1));
			else if(!strcmp(key, "sfx_tenths")) zod_sfx_volume = clamp_tenths(atoi(eq + 1));
			else if(!strcmp(key, "voice_tenths")) zod_voice_volume = clamp_tenths(atoi(eq + 1));
			else if(!strcmp(key, "game_speed")) zod_game_speed = atof(eq + 1);
			else if(!strcmp(key, "upscale")) zod_upscale_mode = atoi(eq + 1);
			else if(!strcmp(key, "view_zoom"))
			{
				zod_view_zoom = lround(atof(eq + 1) * 10.0) / 10.0;
				if(zod_view_zoom < 0.7) zod_view_zoom = 0.7;
				if(zod_view_zoom > 3.0) zod_view_zoom = 3.0;
			}
			else if(!strcmp(key, "menu_scale"))
			{
				zod_menu_scale = atof(eq + 1);
				if(zod_menu_scale < 1.0) zod_menu_scale = 1.0;
				if(zod_menu_scale > 2.0) zod_menu_scale = 2.0;   //#207: cap at 2x (3x glitched)
			}
			else if(!strcmp(key, "bot_difficulty"))
			{
				zod_bot_difficulty = atoi(eq + 1);
				if(zod_bot_difficulty < 0 || zod_bot_difficulty >= MAX_BOT_DIFFICULTY)
					zod_bot_difficulty = BOT_DIFF_NORMAL;
			}
			else if(!strcmp(key, "max_units_per_team"))
			{
				zod_max_units_per_team = atoi(eq + 1);
				if(zod_max_units_per_team < UNIT_LIMIT_MIN) zod_max_units_per_team = UNIT_LIMIT_MIN;
				if(zod_max_units_per_team > UNIT_LIMIT_MAX) zod_max_units_per_team = UNIT_LIMIT_MAX;
			}
			else if(!strcmp(key, "player_name"))
			{
				char *v = eq + 1;
				size_t vl = strlen(v);
				while(vl && (v[vl-1] == '\n' || v[vl-1] == '\r')) v[--vl] = 0;
				zod_player_name = v;
			}
		}

		fclose(fp);
	}

	//env vars override the file for this launch
	{
		const char *e = getenv("ZOD_CLASSIC_MOUSE");
		if(e && e[0]) zod_classic_mouse = (e[0] != '0');
	}
	{
		const char *e = getenv("ZOD_SMOOTH");
		if(e && e[0] == '0') zod_render_smoothing = false;
	}
}

void ZPrefs_Save()
{
	FILE *fp = fopen(prefs_path().c_str(), "w");

	if(!fp) return;

	fprintf(fp, "classic_mouse=%d\n", zod_classic_mouse ? 1 : 0);
	fprintf(fp, "render_smoothing=%d\n", zod_render_smoothing ? 1 : 0);
	fprintf(fp, "volume_tenths=%d\n", zod_volume_setting);
	fprintf(fp, "music_tenths=%d\n", zod_music_volume);
	fprintf(fp, "sfx_tenths=%d\n", zod_sfx_volume);
	fprintf(fp, "voice_tenths=%d\n", zod_voice_volume);
	fprintf(fp, "game_speed=%g\n", zod_game_speed);
	fprintf(fp, "menu_scale=%g\n", zod_menu_scale);
	fprintf(fp, "upscale=%d\n", zod_upscale_mode);
	fprintf(fp, "view_zoom=%g\n", zod_view_zoom);
	fprintf(fp, "bot_difficulty=%d\n", zod_bot_difficulty);
	fprintf(fp, "max_units_per_team=%d\n", zod_max_units_per_team);
	if(zod_player_name.size()) fprintf(fp, "player_name=%s\n", zod_player_name.c_str());
	fclose(fp);
}
