#include "Suggestion.h"
#include <deque>

namespace AI_Suggestion
{
	NOXS; NOSTD;

	class Suggestion
	{
		Vector2i pos;

		xs::EV OffsetY;
		xs::EV Alpha;

		RenderTexture rt;

	public:
		int Clock = 0;
		bool NeedDel = false;

		void Draw(RenWin& window)
		{
			
			Alpha.UpdateAnimation(XEase::EaseBasic::easeOut, 3);
			OffsetY.UpdateAnimation(XEase::EaseBasic::easeOut, 4);

			Sprite s(rt.getTexture());
			s.setPosition({ (float)pos.x,float(pos.y + OffsetY.value) });
			s.setColor(Color(255, 255, 255, Alpha.value / 1.5));
			window.draw(s);

			if (Clock > 0) Clock -= 1;
			else
			{
				if (!Alpha.IsAnimation())
				{
					if (Alpha.value > 0) Alpha.SetAnimation(0, 30);
					else NeedDel = true;
				}
			}
		}

		void Init(Vector2i Pos, std::wstring Text)
		{
			pos = Pos;

			Alpha.SetAnimationStartValue(0);
			Alpha.SetAnimation(255, 30);

			static int BasicOffsetY = WindowSize.y / 20;
			OffsetY.SetAnimationStartValue(BasicOffsetY);
			OffsetY.SetAnimation(0, 30);

			static int FontSize = FONTSIZE * 1.2;


			//计算大小
			static int w = WindowSize.x / 4;
			static int h = WindowSize.y / 25;
			static int Space = WindowSize.x / 30;

			rt.resize({ unsigned int(w),unsigned int(h) });
			rt.clear(Color::Transparent);

			XGraph::SetFillColor(Color(15, 15, 15));
			XGraph::SetColor(User::MainColor);
			static int lw = WindowSize.x / 1000;
			XGraph::LineShape::SetLineWidth(lw);
			XGraph::RectangleShape::FillRoundRect(1, 0, w - 1, h - 1, h / 3, rt);
			XText::SetFontConfig(Color::White, FontSize);
			XText::SetFontAdjust(ADJUST_LEFT, ADJUST_CENTER);
			static int StartX = WindowSize.x / 100;
			XText::Xyprintf(StartX, h / 2, Text, rt);

			rt.display();

			Clock = 120;
		}
	};
	deque<Suggestion> Suggestions;

	void Draw(RenWin& window)
	{
		for (int i = 0; i < Suggestions.size(); i++)
		{
			if (Suggestions[i].NeedDel)
			{
				Suggestions.erase(Suggestions.begin() + i);
				i -= 1;
				continue;
			}
			Suggestions[i].Draw(window);
		}
		
	}

	void Put(Vector2i Pos, wstring Text)
	{
		if(!Suggestions.empty())
		{
			Suggestions.front().NeedDel = true;
		}
		Suggestions.emplace_back();
		Suggestions.back().Init(Pos, Text);
	}
}
