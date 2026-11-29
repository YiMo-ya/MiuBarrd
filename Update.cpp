#include "Update.h"
#include "Shared.h"
#include "User.h"
#include "RightMessage.h"
#include "Video.h"
#include <random>
#include <thread>

NOXS; NOSTD;

void ShowUpdate(RenWin& window)
{
	bool Success = VideoLoader::OpenVideo(L"Update.dll");

	int TextAlpha = 0; bool AlphaDown = false; int Speed = 3;
	IMAGE Text, TextBack;
	XImage::NewImage(Text, ImgPath + L"\\Update\\Text.dll");
	XImage::NewImage(TextBack, ImgPath + L"\\Update\\TextBack.dll");
	Text.color = User::MainColor;

	if(Success)
	{

		bool NeedExit = false;
		int ExitAlpha = 0;

		while (XMsg::IsOpen(window))
		{
			XWindow::DelayFps(window, 60);

			IMAGE Videos;
			if(VideoLoader::GetNowFps(Videos))
			{
				XImage::PutScaleImage(Videos, 0, 0, WindowSize.x / 1920.0, WindowSize.x / 1920.0, window);
			}

			if (!AlphaDown)
			{
				if (TextAlpha + Speed < 255)TextAlpha += Speed;
				else
				{
					TextAlpha = 255;
					AlphaDown = true;
				}
			}
			else
			{
				if (TextAlpha - Speed > 0)TextAlpha -= Speed;
				else
				{
					TextAlpha = 0;
					AlphaDown = false;
				}
			}

			int TextPosX = WindowSize.x / 2, TextPosY = WindowSize.y * 0.8;
			Text.color.a = TextAlpha; TextBack.color.a = TextAlpha;
			static float Scale = WindowSize.x / 7 / 1280.0;
			XImage::PutScaleImage(TextBack, TextPosX, TextPosY, Scale, Scale, window, 0.5, 0.5);
			XImage::PutScaleImage(Text, TextPosX, TextPosY, Scale, Scale, window, 0.5, 0.5);

			if (XMsg::MouseMsg::IsMouseDown(VK::MouseLeft))
			{
				NeedExit = true;
			}
			if (NeedExit)
			{
				if (ExitAlpha + 20 < 255) ExitAlpha += 20;
				else break;
			}

			XGraph::SetFillColor(Color(30, 30, 30, ExitAlpha));
			XGraph::RectangleShape::FillRect_WithoutBorder(0, 0, WindowSize.x, WindowSize.y, window);
		}
	}

	VideoLoader::CloseVideo();
}

bool Update::CheckUpdate(RenWin& window)
{
	ifstream Check("Update.ini");
	if (Check.is_open())
	{
		string ver;
		Check >> ver;
		Check.close();

		if(ver != VER)
		{
			ShowUpdate(window);

			RightMessage::ShowMessage(L"MiuBarrd已更新至" + XString::Convert::utf8_to_wstring(VER), L"更新完成", RightMessageType_SUCCESS, true);

			ofstream Up("Update.ini");
			if (Up.is_open())
			{
				Up << VER;
				Up.close();
			}

			return true;
		}
	}
	else
	{
		Check.close();

		ShowUpdate(window);

		RightMessage::ShowMessage(L"MiuBarrd已更新至" + XString::Convert::utf8_to_wstring(VER), L"更新完成", RightMessageType_SUCCESS, true);

		ofstream Up("Update.ini");
		if (Up.is_open())
		{
			Up << VER;
			Up.close();
		}

		return false;
	}

	return false;
}