#include "zeffect.h"

ZSettings ZEffect::default_settings;
ZSettings *ZEffect::zsettings = &ZEffect::default_settings;
vector<ZEffect*> *ZEffect::effect_list = NULL;
ZMap *ZEffect::zmap = NULL;
double ZEffect::replay_remaining = -1;

double ZEffect::ReplayInitTime(double now, double flight)
{
	if(replay_remaining < 0 || flight <= replay_remaining) return now;
	return now - (flight - replay_remaining);
}

ZEffect::ZEffect(ZTime *ztime_)
{
	killme = false;
	ztime = ztime_;
}

void ZEffect::SetSettings(ZSettings *zsettings_)
{
	zsettings = zsettings_;
}

void ZEffect::SetEffectList(vector<ZEffect*> *effect_list_)
{
	effect_list = effect_list_;
}

void ZEffect::Process()
{

}

bool ZEffect::KillMe()
{
	return killme;
}

effect_flags &ZEffect::GetEFlags()
{
	return eflags;
}
