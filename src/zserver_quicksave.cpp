#include "zserver.h"
#include "zpath_debug.h"
#include "zquicksave.h"
#include "packet_io.h"
#include <map>
#include <stdio.h>
#include <time.h>

using namespace COMMON;

static const int QS_SLOTS = 3;
static const int QS_VERSION = 1;
static const char QS_MAGIC[4] = { 'Z', 'O', 'D', 'Q' };

struct qs_object
{
	unsigned char ot, oid;
	int owner, ref_id, x, y, level, extra_links, health;
	int attack_ref, leader_ref;
	vector<int> minion_refs;
	int grenades;
	int driver_type;
	vector<int> driver_health;
	vector<waypoint> waypoints, rallypoints;
	ZSaveReader state;
	ZSaveReader cooldowns;

	qs_object() : state(NULL, 0), cooldowns(NULL, 0) {}
};

static int qs_replay_player = -1;

static string QuickSaveDirPath(const string &name)
{
	const char *base = SDL_GetBasePath();
	string dir = string(base && *base ? base : "./") + "saves";
	SDL_CreateDirectory(dir.c_str());
	return dir + "/" + name;
}

static void PutWaypoints(ZSaveWriter &w, vector<waypoint> &list)
{
	w.PutInt((int)list.size());
	for(int i=0;i<(int)list.size();i++)
		w.PutBytes(&list[i], sizeof(waypoint));
}

static void GetWaypoints(ZSaveReader &r, vector<waypoint> &list)
{
	list.clear();
	int n = r.GetInt();
	if(!r.CountOk(n, sizeof(waypoint))) return;
	for(int i=0;i<n;i++)
	{
		waypoint wp;
		r.GetBytes(&wp, sizeof(waypoint));
		list.push_back(wp);
	}
}

string ZServer::QuickSavePath(int slot)
{
	char name[64];
	snprintf(name, sizeof(name), "quicksave_%d.sav", slot + 1);
	return QuickSaveDirPath(name);
}

int ZServer::QuickSaveCounter(int slot)
{
	FILE *fp = fopen(QuickSavePath(slot).c_str(), "rb");
	if(!fp) return 0;

	char head[12];
	int got = (int)fread(head, 1, sizeof(head), fp);
	fclose(fp);

	ZSaveReader r(head, got);
	char magic[4];
	r.GetBytes(magic, 4);
	int version = r.GetInt();
	int counter = r.GetInt();

	if(!r.ok || memcmp(magic, QS_MAGIC, 4) || version != QS_VERSION) return 0;
	return counter > 0 ? counter : 0;
}

void ZServer::QuickSave(int player, const char *cam_data, int cam_size)
{
	double now = ztime.ztime;

	if(allow_remote_clients)
	{
		SendNews(player, "quick save only works in single-player games", 0, 0, 0);
		return;
	}

	char *map_data = NULL;
	int map_data_size = 0;
	if(!game_on || !zmap.Loaded() || !zmap.GetMapData(map_data, map_data_size) || !map_data || map_data_size <= 0)
	{
		SendNews(player, "no game running to quick save", 0, 0, 0);
		return;
	}

	int slot = 0, oldest = -1, newest = 0;
	for(int i=0;i<QS_SLOTS;i++)
	{
		int c = QuickSaveCounter(i);
		if(c > newest) newest = c;
		if(oldest == -1 || c < oldest) { oldest = c; slot = i; }
	}

	ZSaveWriter w;
	w.PutBytes(QS_MAGIC, 4);
	w.PutInt(QS_VERSION);
	w.PutInt(newest + 1);
	w.PutInt((int)time(0));

	w.PutString(map_name);
	w.PutString(game_repro_desc);
	w.PutBool(playing_generated_map);
	w.PutInt(current_map_i);
	w.PutInt(max_units_per_team);

	w.PutInt(map_data_size);
	w.PutBytes(map_data, map_data_size);

	w.PutInt(player < (int)player_info.size() ? (int)player_info[player].team : (int)NULL_TEAM);

	w.PutInt(MAX_TEAM_TYPES);
	for(int i=0;i<MAX_TEAM_TYPES;i++)
		w.PutBool(bot_thread[i] != NULL);

	vector<map_zone_info> &zones = zmap.GetZoneInfoList();
	w.PutInt((int)zones.size());
	for(int i=0;i<(int)zones.size();i++)
		w.PutInt((int)zones[i].owner);

	vector<ZObject*> saved;
	for(vector<ZObject*>::iterator i=object_list.begin(); i!=object_list.end(); i++)
	{
		if((*i)->IsDestroyed() && (*i)->CanBeDestroyed()) continue;
		saved.push_back(*i);
	}

	w.PutInt((int)saved.size());
	for(vector<ZObject*>::iterator i=saved.begin(); i!=saved.end(); i++)
	{
		ZObject *obj = *i;
		unsigned char ot, oid;
		int x, y;

		obj->GetObjectID(ot, oid);
		obj->GetCords(x, y);

		w.PutChar(ot);
		w.PutChar(oid);
		w.PutInt((int)obj->GetOwner());
		w.PutInt(obj->GetRefID());
		w.PutInt(x);
		w.PutInt(y);
		w.PutInt(obj->GetLevel());
		w.PutInt((int)obj->GetExtraLinks());
		w.PutInt(obj->GetHealth());

		ZObject *aobj = obj->GetAttackObject();
		w.PutInt(aobj ? aobj->GetRefID() : -1);
		ZObject *lobj = obj->GetGroupLeader();
		w.PutInt(lobj ? lobj->GetRefID() : -1);

		vector<ZObject*> &minions = obj->GetMinionList();
		vector<int> minion_refs;
		for(vector<ZObject*>::iterator m=minions.begin(); m!=minions.end(); m++)
			if(*m) minion_refs.push_back((*m)->GetRefID());
		w.PutInt((int)minion_refs.size());
		for(int m=0;m<(int)minion_refs.size();m++)
			w.PutInt(minion_refs[m]);

		w.PutInt(obj->GetGrenadeAmount());

		w.PutInt(obj->GetDriverType());
		vector<driver_info_s> &drivers = obj->GetDrivers();
		w.PutInt((int)drivers.size());
		for(int d=0;d<(int)drivers.size();d++)
			w.PutInt(drivers[d].driver_health);

		PutWaypoints(w, obj->GetWayPointList());
		PutWaypoints(w, obj->GetRallyPointList());

		ZSaveWriter sw;
		obj->SaveState(sw, now);
		w.PutBlob(sw.buf);
	}

	w.PutBool(cam_size >= 8);
	w.PutInt(cam_size >= 8 ? PacketGetInt(cam_data, 0) : 0);
	w.PutInt(cam_size >= 8 ? PacketGetInt(cam_data, 4) : 0);

	w.PutBool(cam_size >= 20);
	w.PutInt(cam_size >= 20 ? PacketGetInt(cam_data, 8) : 0);
	w.PutInt(cam_size >= 20 ? PacketGetInt(cam_data, 12) : 0);
	w.PutInt(cam_size >= 20 ? PacketGetInt(cam_data, 16) : 0);

	vector<damage_missile> missiles = damage_missile_list;
	missiles.insert(missiles.end(), new_damage_missile_list.begin(), new_damage_missile_list.end());
	w.PutInt((int)missiles.size());
	for(vector<damage_missile>::iterator m=missiles.begin(); m!=missiles.end(); m++)
	{
		w.PutInt(m->x);
		w.PutInt(m->y);
		w.PutInt(m->damage);
		w.PutInt(m->team);
		w.PutInt(m->radius);
		w.PutDouble(m->explode_time - now);
		w.PutInt(m->attacker_ref_id);
		w.PutBool(m->attack_player_given);
		w.PutInt(m->target_ref_id);
	}

	w.PutInt((int)saved.size());
	for(vector<ZObject*>::iterator i=saved.begin(); i!=saved.end(); i++)
	{
		ZSaveWriter cw;
		(*i)->SaveCooldowns(cw, now);
		w.PutBlob(cw.buf);
	}

	string path = QuickSavePath(slot);
	string tmp_path = path + ".tmp";
	FILE *fp = fopen(tmp_path.c_str(), "wb");
	bool written = fp && fwrite(&w.buf[0], 1, w.buf.size(), fp) == w.buf.size();
	if(fp) written = (fclose(fp) == 0) && written;
	if(written)
	{
		remove(path.c_str());
		written = rename(tmp_path.c_str(), path.c_str()) == 0;
	}

	if(!written)
	{
		remove(tmp_path.c_str());
		ZDiag("quick save FAILED writing '%s'", path.c_str());
		SendNews(player, "quick save failed - could not write the save file", 0, 0, 0);
		return;
	}

	char msg[128];
	snprintf(msg, sizeof(msg), "quick saved (slot %d)", slot + 1);
	ZDiag("quick save: slot %d, %d objects, map '%s'", slot + 1, (int)saved.size(), map_name.c_str());
	SendNews(player, msg, 0, 0, 0);
}

void ZServer::QuickLoad(int player)
{
	if(allow_remote_clients)
	{
		SendNews(player, "quick load only works in single-player games", 0, 0, 0);
		return;
	}

	int slot = -1, newest = 0;
	for(int i=0;i<QS_SLOTS;i++)
	{
		int c = QuickSaveCounter(i);
		if(c > newest) { newest = c; slot = i; }
	}

	if(slot < 0)
	{
		SendNews(player, "no quick save found - press F5 in a game to make one", 0, 0, 0);
		return;
	}

	vector<char> file;
	FILE *fp = fopen(QuickSavePath(slot).c_str(), "rb");
	if(fp)
	{
		char buf[4096];
		int got;
		while((got = (int)fread(buf, 1, sizeof(buf), fp)) > 0)
			file.insert(file.end(), buf, buf + got);
		fclose(fp);
	}

	char msg[128];
	if(file.empty() || !QuickLoadFromData(player, &file[0], (int)file.size()))
	{
		snprintf(msg, sizeof(msg), "quick load failed - slot %d is damaged or from another version", slot + 1);
		SendNews(player, msg, 0, 0, 0);
		return;
	}

	snprintf(msg, sizeof(msg), "quick save loaded (slot %d)", slot + 1);
	ZDiag("quick load: slot %d, map '%s'", slot + 1, map_name.c_str());
	BroadCastNews(msg);
}

bool ZServer::QuickLoadFromData(int player, const char *data, int size)
{
	ZSaveReader r(data, size);

	char magic[4];
	r.GetBytes(magic, 4);
	int version = r.GetInt();
	r.GetInt();
	r.GetInt();
	if(!r.ok || memcmp(magic, QS_MAGIC, 4) || version != QS_VERSION) return false;

	string s_map_name = r.GetString();
	string s_repro_desc = r.GetString();
	bool s_generated = r.GetBool();
	int s_map_i = r.GetInt();
	int s_max_units = r.GetInt();

	int map_size = r.GetInt();
	if(!r.CountOk(map_size, 1) || map_size <= 0) return false;
	const char *map_bytes = data + r.pos;
	r.pos += map_size;

	int s_team = r.GetInt();

	bool s_bots[MAX_TEAM_TYPES];
	int team_count = r.GetInt();
	if(team_count != MAX_TEAM_TYPES) return false;
	for(int i=0;i<MAX_TEAM_TYPES;i++)
		s_bots[i] = r.GetBool();

	vector<int> s_zone_owner;
	int zone_count = r.GetInt();
	if(!r.CountOk(zone_count, sizeof(int))) return false;
	for(int i=0;i<zone_count;i++)
		s_zone_owner.push_back(r.GetInt());

	vector<qs_object> recs;
	int obj_count = r.GetInt();
	if(!r.CountOk(obj_count, 1)) return false;
	for(int i=0;i<obj_count && r.ok;i++)
	{
		qs_object o;

		o.ot = r.GetChar();
		o.oid = r.GetChar();
		o.owner = r.GetInt();
		o.ref_id = r.GetInt();
		o.x = r.GetInt();
		o.y = r.GetInt();
		o.level = r.GetInt();
		o.extra_links = r.GetInt();
		o.health = r.GetInt();
		o.attack_ref = r.GetInt();
		o.leader_ref = r.GetInt();

		int n = r.GetInt();
		if(!r.CountOk(n, sizeof(int))) return false;
		for(int m=0;m<n;m++)
			o.minion_refs.push_back(r.GetInt());

		o.grenades = r.GetInt();
		o.driver_type = r.GetInt();

		n = r.GetInt();
		if(!r.CountOk(n, sizeof(int))) return false;
		for(int d=0;d<n;d++)
			o.driver_health.push_back(r.GetInt());

		GetWaypoints(r, o.waypoints);
		GetWaypoints(r, o.rallypoints);
		o.state = r.GetBlob();

		if(o.owner < 0 || o.owner >= MAX_TEAM_TYPES) return false;

		recs.push_back(o);
	}
	if(!r.ok) return false;

	bool s_has_cam = false;
	int s_cam_x = 0, s_cam_y = 0;
	if(r.pos < r.size)
	{
		s_has_cam = r.GetBool();
		s_cam_x = r.GetInt();
		s_cam_y = r.GetInt();
		if(!r.ok) return false;
	}

	bool s_has_stats = false;
	int s_kills = 0, s_lost = 0, s_elapsed_ms = 0;
	if(r.pos < r.size)
	{
		s_has_stats = r.GetBool();
		s_kills = r.GetInt();
		s_lost = r.GetInt();
		s_elapsed_ms = r.GetInt();
		if(!r.ok) return false;
	}

	vector<damage_missile> s_missiles;
	vector<double> s_missile_time;
	if(r.pos < r.size)
	{
		int n = r.GetInt();
		if(!r.CountOk(n, 6 * sizeof(int) + sizeof(double) + 1 + sizeof(int))) return false;
		for(int i=0;i<n;i++)
		{
			damage_missile m;
			m.x = r.GetInt();
			m.y = r.GetInt();
			m.damage = r.GetInt();
			m.team = r.GetInt();
			m.radius = r.GetInt();
			s_missile_time.push_back(r.GetDouble());
			m.attacker_ref_id = r.GetInt();
			m.attack_player_given = r.GetBool();
			m.target_ref_id = r.GetInt();
			s_missiles.push_back(m);
		}
		if(!r.ok) return false;
	}

	if(r.pos < r.size)
	{
		int n = r.GetInt();
		if(n != (int)recs.size()) return false;
		for(int i=0;i<n;i++)
			recs[i].cooldowns = r.GetBlob();
		if(!r.ok) return false;
	}

	string tmp_map = QuickSaveDirPath("quickload.map");
	{
		FILE *fp = fopen(tmp_map.c_str(), "wb");
		if(!fp) return false;
		bool ok = fwrite(map_bytes, 1, map_size, fp) == (size_t)map_size;
		if(fclose(fp) != 0 || !ok) return false;
	}

	menu_first = false;
	playing_generated_map = s_generated;
	max_units_per_team = s_max_units;

	ResetGame();
	new_damage_missile_list.clear();

	map_name = s_map_name;
	game_repro_desc = s_repro_desc;
	reload_same_map = false;
	if(s_map_i >= 0 && s_map_i < (int)map_list.size()) current_map_i = s_map_i;

	if(!zmap.Read(tmp_map.c_str()))
	{
		ZDiag("quick load: saved map would not load - restarting '%s'", s_map_name.c_str());
		DoResetGame(s_map_name);
		return false;
	}

	double now = ztime.ztime;
	std::map<int, ZObject*> by_ref;
	vector<pair<qs_object*, ZObject*> > made;
	int max_ref = -1;

	for(vector<qs_object>::iterator o=recs.begin(); o!=recs.end(); o++)
	{
		ZObject *obj = CreateObject(o->ot, o->oid, o->x, o->y, o->owner, NULL, o->level, (unsigned short)o->extra_links, 100);
		if(!obj) continue;

		obj->SetRefID(o->ref_id);
		by_ref[o->ref_id] = obj;
		made.push_back(make_pair(&*o, obj));
		if(o->ref_id > max_ref) max_ref = o->ref_id;
	}

	next_ref_id = max_ref + 1;

	for(vector<pair<qs_object*, ZObject*> >::iterator i=made.begin(); i!=made.end(); i++)
	{
		qs_object &o = *i->first;
		ZObject *obj = i->second;

		obj->SetDriverType(o.driver_type);
		obj->ClearDrivers();
		for(int d=0;d<(int)o.driver_health.size();d++)
			obj->AddDriver(o.driver_health[d]);

		obj->SetHealth(o.health, zmap);
		if(obj->IsDestroyed()) obj->SetHasProcessedDeath(true);

		if(obj->CanHaveGrenades() || (o.ot == MAP_ITEM_OBJECT && o.oid == GRENADES_ITEM))
			obj->SetGrenadeAmount(o.grenades);

		obj->GetWayPointList() = o.waypoints;
		obj->GetRallyPointList() = o.rallypoints;

		obj->LoadState(o.state, now);
		if(o.cooldowns.size) obj->LoadCooldowns(o.cooldowns, now);
	}

	for(vector<pair<qs_object*, ZObject*> >::iterator i=made.begin(); i!=made.end(); i++)
	{
		qs_object &o = *i->first;
		ZObject *obj = i->second;
		std::map<int, ZObject*>::iterator f;

		if(o.attack_ref != -1 && (f = by_ref.find(o.attack_ref)) != by_ref.end())
			obj->SetAttackObject(f->second);

		if(o.leader_ref != -1 && (f = by_ref.find(o.leader_ref)) != by_ref.end())
			obj->SetGroupLeader(f->second);

		for(int m=0;m<(int)o.minion_refs.size();m++)
			if((f = by_ref.find(o.minion_refs[m])) != by_ref.end())
				obj->AddGroupMinion(f->second);
	}

	for(vector<pair<qs_object*, ZObject*> >::iterator i=made.begin(); i!=made.end(); i++)
	{
		qs_object &o = *i->first;
		if(o.ot != MAP_ITEM_OBJECT || o.oid != FLAG_ITEM) continue;

		map_zone_info *the_zone = zmap.GetZone(o.x, o.y);
		if(the_zone) ((OFlag*)i->second)->SetZone(the_zone, zmap, object_list);
	}

	for(vector<pair<qs_object*, ZObject*> >::iterator i=made.begin(); i!=made.end(); i++)
		if(i->first->ot == BUILDING_OBJECT)
			i->second->SetOwner((team_type)i->first->owner);

	vector<map_zone_info> &zones = zmap.GetZoneInfoList();
	for(int i=0;i<(int)zones.size() && i<(int)s_zone_owner.size();i++)
		if(s_zone_owner[i] >= 0 && s_zone_owner[i] < MAX_TEAM_TYPES)
			zones[i].owner = (team_type)s_zone_owner[i];

	buildlist.SetMapHasBridges(MapHasBridges());
	ResetZoneOwnagePercentages();
	CheckUnitLimitReached();

	for(int i=0;i<(int)s_missiles.size();i++)
	{
		s_missiles[i].explode_time = now + s_missile_time[i];
		damage_missile_list.push_back(s_missiles[i]);
	}

	start_pause_at_ztime = -1;
	do_reset_game = false;
	end_return_to_menu = false;
	game_on = true;

	for(int t=0;t<MAX_TEAM_TYPES;t++)
		if(s_bots[t] && !bot_thread[t]) StartBot(t);

	if(player < (int)player_info.size() && s_team > NULL_TEAM && s_team < MAX_TEAM_TYPES && player_info[player].team != s_team)
		ChangePlayerTeam(player, s_team);

	qs_replay_player = player;
	server_socket.SendMessageAll(RESET_GAME, NULL, 0);

	if(s_has_cam && player < (int)player_info.size())
	{
		char cam[8];
		PacketSetInt(cam, 0, s_cam_x);
		PacketSetInt(cam, 4, s_cam_y);
		server_socket.SendMessage(player, SET_CAMERA, cam, sizeof(cam));
	}

	if(s_has_stats && player < (int)player_info.size())
	{
		char stats[12];
		PacketSetInt(stats, 0, s_kills);
		PacketSetInt(stats, 4, s_lost);
		PacketSetInt(stats, 8, s_elapsed_ms);
		server_socket.SendMessage(player, SET_MATCH_STATS, stats, sizeof(stats));
	}

	return true;
}

void ZServer::SendQuickLoadMissiles(int player)
{
	if(player != qs_replay_player) return;
	qs_replay_player = -1;

	double now = ztime.ztime;
	for(vector<damage_missile>::iterator m=damage_missile_list.begin(); m!=damage_missile_list.end(); m++)
	{
		if(m->attacker_ref_id < 0 || m->explode_time <= now) continue;

		char buf[16];
		PacketSetInt(buf, 0, m->attacker_ref_id);
		PacketSetInt(buf, 4, m->x);
		PacketSetInt(buf, 8, m->y);
		PacketSetInt(buf, 12, (int)((m->explode_time - now) * 1000));
		server_socket.SendMessage(player, REPLAY_MISSILE, buf, sizeof(buf));
	}
}
