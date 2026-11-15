#include "zgui_main_menu_widgets.h"

GMMWSlider::GMMWSlider() : ZGMMWidget()
{
	widget_type = MMSLIDER_WIDGET;

	rerender = true;
	value = 0;
	max_value = 10;
	dragging = false;
	hovered = false;
	h = GMMWBUTTON_HEIGHT;
}

void GMMWSlider::SetValue(int value_)
{
	if(dragging) return;

	ApplyValue(value_);
}

void GMMWSlider::ApplyValue(int value_)
{
	if(value_ < 0) value_ = 0;
	if(value_ > max_value) value_ = max_value;
	if(value_ == value) return;

	value = value_;
	rerender = true;
}

bool GMMWSlider::SetValueFromX(int x_)
{
	int previous_value = value;

	if(w > 0 && max_value > 0)
		ApplyValue(((x_ - x) * max_value + (w >> 1)) / w);

	return value != previous_value;
}

bool GMMWSlider::Click(int x_, int y_)
{
	if(!active) return false;
	if(!WithinDimensions(x_, y_)) return false;

	dragging = true;
	SetValueFromX(x_);

	return true;
}

bool GMMWSlider::UnClick(int x_, int y_)
{
	bool was_dragging = dragging;

	dragging = false;

	return was_dragging;
}

bool GMMWSlider::Motion(int x_, int y_)
{
	hovered = (active && WithinDimensions(x_, y_));

	if(!active || !dragging) return false;

	return SetValueFromX(x_);
}

bool GMMWSlider::WheelUpButton()
{
	if(!active || !hovered || value >= max_value) return false;

	SetValue(value + 1);

	return true;
}

bool GMMWSlider::WheelDownButton()
{
	if(!active || !hovered || value <= 0) return false;

	SetValue(value - 1);

	return true;
}

void GMMWSlider::MakeImages()
{
	if(!rerender) return;
	if(w < 8 || h < 4 || max_value <= 0) return;

	const int handle_w = 3;
	SDL_Rect box;

	bar_img.LoadNewSurface(w, h);

	box.x = 1; box.y = 1; box.w = w - 2; box.h = h - 2;
	bar_img.FillRectOnToMe(&box, 50, 50, 50);

	box.w = (w - 2) * value / max_value;
	if(box.w > 0) bar_img.FillRectOnToMe(&box, 0, 110, 0);

	box.x = 1 + (w - 2 - handle_w) * value / max_value;
	box.w = handle_w;
	bar_img.FillRectOnToMe(&box, 230, 200, 0);

	char buf[16];
	snprintf(buf, sizeof(buf), ": %d%%", 100 * value / max_value);
	text_img.LoadBaseImage(ZFontEngine::GetFont(YELLOW_MENU_FONT).Render((label + buf).c_str()));

	rerender = false;
}

void GMMWSlider::DoRender(ZMap &the_map, SDL_Surface *dest, int tx, int ty)
{
	if(!active) return;

	tx += x;
	ty += y;

	MakeImages();

	if(bar_img.GetBaseSurface())
		bar_img.BlitSurface(NULL, tx, ty);

	if(text_img.GetBaseSurface())
		text_img.BlitSurface(NULL, (tx + (w >> 1)) - (text_img.GetBaseSurface()->w >> 1), ty + 3);
}
