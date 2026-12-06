#pragma once
#include "Xs/Xs.h"
#include "Shared.h"
#include "User.h"

namespace AI_Suggestion
{
	NOXS; NOSTD;
	void Draw(RenWin& window);

	void Put(Vector2i Pos,wstring Text);
}