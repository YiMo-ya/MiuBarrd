#include "ShareCamera.h"
#include "ShareImage.h"
#include "ShareFile.h"
#include "Debug.h"
#include "Write.h"
#include "Tool.h"
#include "Shared.h"
#include "Message.h"
#include "BottomMessage.h"
#include "RightMessage.h"
#include "User.h"
#include "Camera.h"
#include "ImageScan.h"
#include "Suggestion.h"
#include <stack>

NOXS; NOSTD;

//全局触控数量
int TouchNum = 0;

//辅助函数
#pragma region MyRegion

bool IsTouching()
{
	return ((XMsg::KeyMsg::Keystate(0x01) || XMsg::MouseMsg::IsMouseDown(MouseLeft)
		|| XMsg::KeyMsg::Keystate(0x02) || XMsg::MouseMsg::IsMouseDown(MouseRight)) && TouchNum < 2) || TouchNum > 0;
}

void Clamp(int& v, int MIN, int MAX)
{
	if (MIN > MAX) swap(MIN, MAX);

	v = max(MIN, v);
	v = min(MAX, v);
}

//自定义颜色
#pragma region MyRegion

static Vector2i GetMin(Vector2i size, float Scale)
{
	int sizeReturn = min(size.x, size.y);
	sizeReturn *= Scale;
	return Vector2i{ sizeReturn ,sizeReturn };
}

static VertexArray createGradientRectangle(
	const Vector2f& position,
	const Vector2f& size,
	const Color& topColor,
	const Color& bottomColor)
{
	// 使用 Triangles，需要6个顶点（2个三角形）
	VertexArray vertices(PrimitiveType::Triangles, 6);

	// 定义矩形的四个角点
	Vector2f topLeft = position;
	Vector2f topRight = position + Vector2f(size.x, 0);
	Vector2f bottomRight = position + size;
	Vector2f bottomLeft = position + Vector2f(0, size.y);

	// 第一个三角形 (左上 -> 右上 -> 左下)
	vertices[0].position = topLeft;
	vertices[0].color = topColor;      // 顶部颜色

	vertices[1].position = topRight;
	vertices[1].color = topColor;      // 顶部颜色

	vertices[2].position = bottomLeft;
	vertices[2].color = bottomColor;   // 底部颜色

	// 第二个三角形 (右上 -> 右下 -> 左下)
	vertices[3].position = topRight;
	vertices[3].color = topColor;      // 顶部颜色

	vertices[4].position = bottomRight;
	vertices[4].color = bottomColor;   // 底部颜色

	vertices[5].position = bottomLeft;
	vertices[5].color = bottomColor;   // 底部颜色

	return vertices;
}

static void DrawGradientRect(int x, int y, int w, int h, Color TopColor, Color BottomColor, RenderWindow& window)
{
	// 绘制渐变矩形
	auto gradient = createGradientRectangle(
		Vector2f(x, y),
		Vector2f(w, h),
		TopColor,   // 顶部
		BottomColor    // 底部
	);

	window.draw(gradient);
}

// 颜色选择窗口（公开实现，与 Tool.h 中的声明保持一致；
// 不可加 static，否则其他翻译单元（如 Set.cpp）无法链接到该符号）
Color ChooseColorWindow(const Color& cancelColor, RenderWindow& window)
{
	Color ReturnColor = cancelColor;
	Color ChooseColorA = cancelColor;

	static Vector2i LastMousePos = { 0,0 };

	IMAGE ColorChooseImage;
	if (!XImage::NewImage(ColorChooseImage, ImgPath + L"\\Color.dll"))
	{
		MsgS WrongMsg;
		WrongMsg.audio = 2;
		WrongMsg.text = "初始化控件错误";
		WrongMsg.title = "错误";
		WrongMsg.buttons = { "确定" };
		WrongMsg.Ico = ICOTYPE_ERROR;
		Message::ShowMessage(WrongMsg, L"MiuBarrd");

		return cancelColor;
	}

	RenderWindow ColorChooseWindow;
	XWindow::CreateGraphWindow(ColorChooseWindow, L"选择颜色", -1, -1, ScreenSize.x / 3, ScreenSize.y / 2, Style::Default);

	HWND hWnd = ColorChooseWindow.getNativeHandle();
	SetWindowLongPtr(hWnd, GWL_EXSTYLE,
		WS_EX_TOPMOST);
	SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
	ColorChooseWindow.requestFocus();

	Image icon;
	icon.loadFromFile(ImgPath + L"Icon.dll");
	ColorChooseWindow.setIcon(icon);

	ColorChooseWindow.setMinimumSize(Vector2u(ScreenSize.x / 3, ScreenSize.y / 2));

	XWindow::DWM::SetWindowBackType(ColorChooseWindow, BACKTYPE_BLUR);
	XWindow::DWM::ExtendIntoClientArea(ColorChooseWindow, -1, -1, -1, -1);
	XWindow::DWM::SetWindowDarkMode(ColorChooseWindow, true);

	SetWindowPos(ColorChooseWindow.getNativeHandle(), HWND_TOPMOST, (ScreenSize.x - ColorChooseWindow.getSize().x) / 2,
		(ScreenSize.y - ColorChooseWindow.getSize().y) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

	Vector2i ChooseArrow = LastMousePos;

	int BrightPrecent = 100;
	bool isExit = false;

	const wstring buttonText[2] = { L"选取",L"取消" };

	int buttonWidth = ScreenSize.x / 14;
	int buttonHeight = ScreenSize.y / 27;

	while (1)
	{
		XWindow::DelayFps(ColorChooseWindow, 30);
		ColorChooseWindow.clear(Color::Transparent);

		Vector2i WindowSizeTemp = XWindow::GetWindowSize(ColorChooseWindow);

		XGraph::SetFillColor(Color(10, 10, 10, 100));
		XGraph::RectangleShape::FillRect_WithoutBorder(0, 0, WindowSizeTemp.x, WindowSizeTemp.y, ColorChooseWindow);

		Vector2i ColorImgSize = GetMin(WindowSizeTemp, 0.7);
		XImage::PutScaleImage(ColorChooseImage,
			ScreenSize.x / 100, ScreenSize.y / 70 + ScreenSize.y / 15,
			ColorImgSize.x / 512.0, ColorImgSize.y / 512.0, ColorChooseWindow);

		Vector2i imgPos(ScreenSize.x / 100, ScreenSize.y / 70 + ScreenSize.y / 15);

		if (IsIconic(ColorChooseWindow.getNativeHandle()))
		{
			ShowWindow(ColorChooseWindow.getNativeHandle(), SW_RESTORE);
		}

		if (XMsg::MouseMsg::IsMousePress(VK::MouseLeft))
		{
			Vector2i MP = XMsg::MouseMsg::GetMousePosWindow();

			// 检查是否点击在图片区域内
			if (MP.x >= imgPos.x - ScreenSize.x / 100 && MP.x <= imgPos.x + ColorImgSize.x + ScreenSize.x / 100 &&
				MP.y >= imgPos.y - ScreenSize.x / 100 && MP.y <= imgPos.y + ColorImgSize.y + ScreenSize.x / 100)
			{
				if (MP.x < imgPos.x) MP.x = imgPos.x;
				if (MP.x > imgPos.x + ColorImgSize.x) MP.x = imgPos.x + ColorImgSize.x;
				if (MP.y < imgPos.y) MP.y = imgPos.y;
				if (MP.y > imgPos.y + ColorImgSize.y) MP.y = imgPos.y + ColorImgSize.y;

				// 将窗口坐标映射到图片像素坐标
				// 先取出纹理尺寸
				Vector2u srcSize = ColorChooseImage.texture.getSize();
				if (srcSize.x > 0 && srcSize.y > 0)
				{
					float fx = (MP.x - imgPos.x) / static_cast<float>(ColorImgSize.x);
					float fy = (MP.y - imgPos.y) / static_cast<float>(ColorImgSize.y);

					unsigned int ix = static_cast<unsigned int>(floorf(fx * srcSize.x));
					unsigned int iy = static_cast<unsigned int>(floorf(fy * srcSize.y));
					if (ix >= srcSize.x) ix = srcSize.x - 1;
					if (iy >= srcSize.y) iy = srcSize.y - 1;

					// 通过 copyToImage 读取像素
					Image img = ColorChooseImage.texture.copyToImage();
					Color sc = img.getPixel(Vector2u(ix, iy));

					ChooseArrow = MP; LastMousePos = MP;

					ChooseColorA = Color(sc.r, sc.g, sc.b, sc.a);
					ReturnColor = XColor::AdjustColorBright(ChooseColorA, BrightPrecent);
				}
			}

			if (XMsg::MouseMsg::IsMouseIn(ScreenSize.x / 20 + ColorImgSize.x, ScreenSize.y / 70 + ScreenSize.y / 15 - ScreenSize.x / 100,
				ScreenSize.x / 75, ColorImgSize.y + ScreenSize.x / 50))
			{
				if (MP.y < ScreenSize.y / 70 + ScreenSize.y / 15) MP.y = ScreenSize.y / 70 + ScreenSize.y / 15;
				if (MP.y > ScreenSize.y / 70 + ScreenSize.y / 15 + ColorImgSize.y) MP.y = ScreenSize.y / 70 + ScreenSize.y / 15 + ColorImgSize.y;
				BrightPrecent = 100 - (MP.y - (ScreenSize.y / 70 + ScreenSize.y / 15)) * 100 / ColorImgSize.y;

				ReturnColor = XColor::AdjustColorBright(ChooseColorA, BrightPrecent);
			}

		}

		XGraph::SetColor(Color(150, 150, 150));
		XGraph::LineShape::SetLineWidth(ScreenSize.x / 480);
		XGraph::LineShape::Line(ChooseArrow.x - ScreenSize.x / 100, ChooseArrow.y, ChooseArrow.x + ScreenSize.x / 100, ChooseArrow.y, ColorChooseWindow);
		XGraph::LineShape::Line(ChooseArrow.x, ChooseArrow.y - ScreenSize.x / 100, ChooseArrow.x, ChooseArrow.y + ScreenSize.x / 100, ColorChooseWindow);


		XGraph::SetFillColor(ReturnColor);
		int width = ScreenSize.x / 50;
		XGraph::RectangleShape::FillRect_WithoutBorder(
			ScreenSize.x / 50 + ColorImgSize.x, ScreenSize.y / 70 + ScreenSize.y / 15,
			width, ColorImgSize.y, ColorChooseWindow);

		DrawGradientRect(ScreenSize.x / 20 + ColorImgSize.x, ScreenSize.y / 70 + ScreenSize.y / 15,
			width * 2 / 3, ColorImgSize.y, XColor::AdjustColorBright(ChooseColorA, 100), XColor::AdjustColorBright(ChooseColorA, 0),
			ColorChooseWindow);

		XGraph::SetFillColor(Color(100, 100, 100));
		XGraph::CircleShape::FillCircle_WithoutBorder(
			ScreenSize.x / 20 + ColorImgSize.x + width / 3, ScreenSize.y / 70 + ScreenSize.y / 15 + ColorImgSize.y * (100 - BrightPrecent) / 100,
			width / 3, ColorChooseWindow);
		XGraph::SetFillColor(Color(255, 255, 255));
		XGraph::CircleShape::FillCircle_WithoutBorder(
			ScreenSize.x / 20 + ColorImgSize.x + width / 3, ScreenSize.y / 70 + ScreenSize.y / 15 + ColorImgSize.y * (100 - BrightPrecent) / 100,
			width / 5, ColorChooseWindow);

		if (XMsg::IsClose(ColorChooseWindow))
		{
			ReturnColor = cancelColor;
			break;
		}
		if (isExit)
		{
			break;
		}
		if (!ColorChooseWindow.hasFocus())
		{
			ColorChooseWindow.requestFocus();
		}

		for (int i = 0; i < 2; i++)
		{
			if (i == 0)
			{
				XGraph::SetFillColor(XColor::DarkColor(User::MainColor, 0.3));
				XGraph::LineShape::SetLineWidth(ScreenSize.x / 500);
				XGraph::RectangleShape::FillRoundRect_WithoutBorder(WindowSizeTemp.x - buttonWidth * (i + 1) * 6 / 5, WindowSizeTemp.y - buttonHeight * 7 / 5,
					buttonWidth, buttonHeight, buttonHeight / 3, ColorChooseWindow);
			}
			else
			{
				XGraph::SetColor(XColor::DarkColor(XColor::GrayColor(User::MainColor, 0.6), 0.5));
				XGraph::LineShape::SetLineWidth(ScreenSize.x / 500);
				XGraph::RectangleShape::RoundRect(WindowSizeTemp.x - buttonWidth * (i + 1) * 6 / 5, WindowSizeTemp.y - buttonHeight * 7 / 5,
					buttonWidth, buttonHeight, buttonHeight / 3, ColorChooseWindow);
			}

			if (i == 0) XText::SetFontColor(Color::White);
			else XText::SetFontColor(Color(200, 200, 200));
			XText::SetFontSize(ScreenSize.x / 100);
			XText::SetFontAdjust(ADJUST_CENTER, ADJUST_CENTER);
			XText::SetFontColor(Color::White);
			XText::Xyprintf(WindowSizeTemp.x - buttonWidth * (i + 1) * 6 / 5 + buttonWidth / 2,
				WindowSizeTemp.y - buttonHeight * 7 / 5 + buttonHeight / 2, buttonText[i], ColorChooseWindow);

			if (XMsg::MouseMsg::IsMouseDown(VK::MouseLeft)
				&&
				XMsg::MouseMsg::IsMouseIn(WindowSizeTemp.x - buttonWidth * (i + 1) * 6 / 5, WindowSizeTemp.y - buttonHeight * 7 / 5,
					buttonWidth, buttonHeight))
			{
				if (i == 1)
				{
					ReturnColor = cancelColor;
				}
				isExit = true;
				break;
			}
		}

		for (int i = 0; i < 3; i++)
		{
			int W = WindowSizeTemp.x - (ScreenSize.x / 20 + ColorImgSize.x + width * 2 / 3) - ScreenSize.x / 50;
			int X = ScreenSize.x / 20 + ColorImgSize.x + width * 2 / 3 + ScreenSize.x / 100;
			int H = ScreenSize.y / 25;
			int Y = ScreenSize.y / 70 + ScreenSize.y / 15 + i * H * 13 / 10;

			XGraph::SetFillColor(Color(70, 70, 70));
			XGraph::SetColor(ReturnColor);

			XGraph::RectangleShape::FillRoundRect_WithoutBorder(X, Y, W, H, H / 5, ColorChooseWindow);
			XGraph::LineShape::SetLineWidth(ScreenSize.x / 480);
			XGraph::LineShape::Line(X + H / 10, Y + H - ScreenSize.x / 960, X + W - H / 10, Y + H - ScreenSize.x / 960, ColorChooseWindow);

			XText::SetFontSize(ScreenSize.x / 100);
			XText::SetFontColor(Color::White);
			XText::SetFontAdjust(ADJUST_CENTER, ADJUST_CENTER);

			wstring text;

			if (i == 0) text = L"R：" + to_wstring(ReturnColor.r);
			if (i == 1) text = L"G：" + to_wstring(ReturnColor.g);
			if (i == 2) text = L"B：" + to_wstring(ReturnColor.b);
			XText::Xyprintf(X + W / 2, Y + H / 2, text, ColorChooseWindow);
		}
	}

	XMsg::ResetCloseMsg();

	XMsg::ClearMsg();
	XMsg::UpdateMsg(window);
	XMsg::ClearMsg();

	ColorChooseWindow.close();

	XWindow::SetBackGroundColor(User::BackColor);
	return ReturnColor;
}

#pragma endregion

#pragma endregion

//启用展台
bool WriteCamera::EnableWriteCamera = false;
bool WriteCamera::EnableAutoPhoto = false;
bool WriteCamera::EnableShareCamera = false;

//刷新页面
bool FlushWriteLayer = false;
bool FlushImageLayer = false;

//思维导图节点数据（extern 声明：定义见下方「思维导图」区域，
// 此处提前声明供 Write::Show 处理调色请求时访问）
extern vector<MindMap::Node> MindMapNodes;

//按编号查找节点下标，找不到返回 -1（前向声明，定义见思维导图区域）
static int MindMapIndexOf(int id);

//归位量
EV2 ResetPos;

//橡皮擦大小
int Write::EraseSize = 40;
const int EraseBasicSize = 40;
//是否擦除
bool IsErasing = false;

//页码
int Write::TotalPage = 0, Write::Page = 0;

//暂停书写时间
static int WriteStopTime = 0;

//最大储存块
const int MAX_MEMORY_BLOCK = 1500;

//页面数据
#pragma region MyRegion

struct WriteData
{
	Color color = Color::White;
	float x, y, x2, y2;

	float w = 1;

	//柳叶笔用
	int StartX = -1, StartY = -1;
	//荧光笔专用
	bool Light = false;

	bool TempLayer = false;

	// 贝塞尔曲线展开后的采样点（世界坐标，首元素为 x/y、末元素为 x2/y2）。
	// 由 WriteSub 在落笔时一次性算好；绘制阶段只按这些点连线段，不再做任何坐标变换。
	// 为空时表示本段未参与曲线平滑，绘制退化为单条 from→to 直线。
	vector<Vector2f> CurvePts;
};

//临时书写数据
vector< WriteData > WriteDataTemp;

struct UnDoStack
{
	int Index;
	vector<WriteData> UnDoData;

	// 整页快照：清屏（EraseAll）时使用。
	// 为空表示这是一次「单行操作」的撤销记录（用 Index + UnDoData 定位与恢复）；
	// 非空表示这是一次「整页清空」的撤销记录，恢复时直接整体回填 Data。
	//
	// 之所以需要它：旧实现只把 Data.back() 入栈，若页面存在多行
	// （超过 MAX_MEMORY_BLOCK 后自动分块），撤销只能恢复最后一行，
	// 其余行永久丢失，表现为「清屏后撤销只能恢复一部分内容」。
	vector<vector<WriteData>> PageSnapshot;

	// 批量擦除快照：拖动橡皮擦一次连续擦除时使用。
	// 键 = 被擦除笔画所在的行下标，值 = 该行「本次擦除前」的完整内容。
	// 一次擦除动作（按下到抬起）可能命中同一行/多行的多条笔画，
	// 此时把它整体作为「一步」入栈，撤销时一次性回填，而不是每条笔画各占一步。
	// 为空表示这不是批量擦除操作。
	vector<pair<int, vector<WriteData>>> EraseSnapshot;
};

struct ImageStruct
{
	wstring path;

	IMAGE img;
	Vector2i pos = { 0,0 };

	int rote = 0;

	int w, h;
};
struct PageDataS
{
	vector < vector < WriteData > > Data;
	stack < UnDoStack > UnDoData;

	vector< ImageStruct > Images;

	Vector2i CameraPos;
	int Scale = 100;

	bool ShowCamera = false;
};
vector< PageDataS > PageData = { PageDataS()};

//展台专用页面数据
vector< PageDataS > CameraPageData = { PageDataS() };

//获取当前正在使用的页面数据引用
PageDataS& GetCurPage()
{
	// 展台专用页使用独立的页面数据，避免与普通板书页互相干扰
	if (WriteCamera::EnableWriteCamera) return CameraPageData[Write::Page];
	else return PageData[Write::Page];
}

#pragma endregion

//SDF 线段抗锯齿
#pragma region MyRegion

// 着色器内线段数上界（编译期常量）。必须是字面量，GLSL 需要编译期常量做数组与循环上界；
#define SDF_MAX_SEGS 256

// ============================================================================
// 【笔迹连接处形态调参区】—— 只改这里就能调出最优观感，无需动下方实现
// ============================================================================
// 半圆帽外溢系数：线段端点处保留的圆帽半径 = 半线宽 × 本系数。
//   1.0  = 完整圆帽，接缝处半圆叠加最明显（传统胶囊笔迹）；
//   0.0  = 完全无圆帽，接缝处绝对平齐，但笔迹起末两端会变成方头；
//   0.5~0.8 通常最自然：接缝凸起基本消失，笔尖仍是圆润的。
// 调小一个数值不行就继续往下压，每次 0.05 试，找出「接缝不鼓 + 笔尖不方」的平衡点。
#define SDF_CAP_SCALE 0.95f

// 接缝处「主体权重」锐度：控制像素在接近线段端点时，何时从「圆角场」切换到「平行场」。
//   值越大 → 越早认作端点区域，圆帽越容易被压小（接缝更平），但过大会让笔尖变方；
//   值越小 → 越晚切换，圆帽保留越多（更圆润，但接缝可能重新鼓出）。
// 与 SDF_CAP_SCALE 配合调：先定 CAP_SCALE，再用本值微调笔尖圆润度。
#define SDF_JOINT_SHARPNESS 10.0f

static const char* kSDFLineFragment = R"(
uniform vec2  uSegs[512];     // 线段端点打包：偶数项=起点，奇数项=终点（画布像素）
uniform float uHalfW;         // 半线宽（像素）
uniform int   uCount;         // 有效线段数
uniform float uAlpha;         // 整体不透明度（荧光笔用）
uniform float uFeather;       // 额外羽化半径（像素），用于把硬边过渡加宽
uniform float uCapScale;      // 端点圆帽半径占半线宽的比例（0=方头齐平，1=完整圆帽）
uniform float uSharpness;     // 接缝圆角场→平行场的过渡锐度（越大越早压平端点）

void main()
{
    vec2 p = gl_TexCoord[0].xy;

    // ---- 安全半径：只用于早退，不参与 AA ----
    float aa0 = max(uFeather, 0.75);
    float r   = uHalfW + aa0 + 1.0;
    float r2  = r * r;

    float d2 = 1e20;
    float capBlend = 0.0;   // 记录最近线段的端点混合系数
    float tClosest = 0.0;
    float seam = 0.0;       // 1.0 = 像素落在两段等距的接缝带上

    for (int i = 0; i < uCount; i++)
    {
        vec2 a = uSegs[i * 2];
        vec2 b = uSegs[i * 2 + 1];

        // 粗剔除（不影响 AA，只是性能）
        vec2 lo = min(a, b) - vec2(r);
        vec2 hi = max(a, b) + vec2(r);
        if (p.x < lo.x || p.x > hi.x || p.y < lo.y || p.y > hi.y)
            continue;

        vec2 pa = p - a;
        vec2 ba = b - a;
        float denom = dot(ba, ba);
        float t = denom > 1e-6 ? dot(pa, ba) / denom : 0.0;
        float h = clamp(t, 0.0, 1.0);

        vec2 diff = pa - ba * h;
        float segD2 = dot(diff, diff);

        if (segD2 < d2)
        {
            d2 = segD2;
            tClosest = t;
            float hp = min(h, 1.0 - h);          // 0=端点, 0.5=中段
            capBlend = clamp(hp * uSharpness, 0.0, 1.0);
            seam = 0.0;
        }
        else if (abs(segD2 - d2) < 0.75)         // 与次近距离相当 → 接缝带
        {
            seam = 1.0;
        }
    }

    // ---- 只有"完全不可能有像素覆盖"时才丢弃 ----
    if (d2 > r2)
        discard;

    // ---- 真实有向距离 ----
    float d = sqrt(d2);

    // 端点圆帽修正（放在 sqrt 之后，避免污染距离场）
    float capWidth = mix(uCapScale, 1.0, capBlend);
    capWidth = mix(capWidth, 1.0, seam);         // 接缝处不收窄
    d /= max(capWidth, 1e-3);

    // SDF：内部 < 0
    d -= uHalfW;

    // ---- 稳定 AA（本次唯一的实质改动）----
    // 端点/连接处 d 不可微，fwidth(d) 会突变到很大，过渡带被撑宽后
    // 又被上面的早退半径切断 → 硬白边。故 fwidth 只用于"让斜线更细"，
    // 绝不允许超过早退预留的余量 aa0。
    float aaGeom = clamp(fwidth(d), 0.0, aa0);
    float aa     = max(aaGeom, aa0);

    // 标准解析覆盖
    float alpha = smoothstep(-aa, aa, -d);

    // Hermite 微调（保留你原来的手感）
    alpha = clamp(alpha * alpha * (3.0 - 2.0 * alpha), 0.0, 1.0);

    if (alpha <= 0.001)
        discard;

    float outAlpha = clamp(gl_Color.a * uAlpha * alpha, 0.0, 1.0);
    gl_FragColor = vec4(gl_Color.rgb, outAlpha);
}
)";

/// <summary>
/// SDF 线段渲染器：把一批同色同宽线段以"单个 quad + 距离场"的方式绘制。
/// draw call 恒为 1 次，AA 质量与最终呈现分辨率无关，替代 RenderTexture 超采样。
/// </summary>
class SDFLineRenderer
{
public:
    /// <summary>单批可容纳的最大线段数（受 uniform 数组长度限制）。</summary>
    static const int kMaxSegs = 256;

    /// <summary>获取全局唯一实例。</summary>
    static SDFLineRenderer& Instance()
    {
        static SDFLineRenderer inst;
        return inst;
    }

    /// <summary>着色器是否可用；失败时调用方应回退到普通绘制。</summary>
    bool Ready()
    {
        if (m_tried) return m_ready;
        m_tried = true;

        if (!sf::Shader::isAvailable()) return false;

        m_ready = m_shader.loadFromMemory(kSDFLineFragment, sf::Shader::Type::Fragment);
        return m_ready;
    }

    /// <summary>
    /// 绘制一批线段。
    /// </summary>
    /// <param name="target">绘制目标（窗口或 RenderTexture）。</param>
    /// <param name="segs">端点数组，两两一组表示一条线段，单位为目标像素坐标。</param>
    /// <param name="segCount">线段条数，超过 kMaxSegs 时截断。</param>
    /// <param name="halfW">半线宽（像素）。</param>
    /// <param name="color">颜色，alpha 参与混合。</param>
    /// <param name="alpha">额外整体不透明度，荧光笔传 150/255，其余传 1.0。</param>
	/// <param name="roundCap">
	/// 连接/端帽形态：true=传统完整圆帽胶囊笔迹（接缝处半圆叠加，圆形突出最明显）；
	/// false=按文件开头的 SDF_CAP_SCALE 压小端点圆帽（接缝处平齐，笔尖仍保留圆润）。
	/// </param>
	void Draw(sf::RenderTarget& target,
		const sf::Glsl::Vec2* segs,
		int segCount,
		float halfW,
		const sf::Color& color,
		float alpha,
		bool roundCap = false)
	{
		if (!Ready() || segCount <= 0) return;
		if (segCount > kMaxSegs) segCount = kMaxSegs;

		sf::Vector2f size(target.getSize());
		if (size.x <= 0.f || size.y <= 0.f) return;

		// 数组 uniform 必须走 setUniformArray 重载（setUniform 不接受指针 + 长度）
		m_shader.setUniformArray("uSegs", segs, (std::size_t)kMaxSegs * 2);
		m_shader.setUniform("uHalfW", halfW);
		m_shader.setUniform("uCount", segCount);
		m_shader.setUniform("uAlpha", alpha);
		// 端点帽比例交给文件开头的可调常量，roundCap 只用于整批切换「完整圆帽 / 压平」
		m_shader.setUniform("uCapScale", roundCap ? 1.f : SDF_CAP_SCALE);
		m_shader.setUniform("uSharpness", SDF_JOINT_SHARPNESS);
		float feather = halfW * 0.2f;
		if (feather > 1.5f) feather = 1.5f;
		if (feather < 0.6f) feather = 0.6f;
		m_shader.setUniform("uFeather", feather);

		// 包围盒计算（不变）
		float minX = segs[0].x, maxX = segs[0].x;
		float minY = segs[0].y, maxY = segs[0].y;
		for (int i = 0; i < segCount; ++i)
		{
			const float x = segs[i * 2].x, y = segs[i * 2].y;
			const float x2 = segs[i * 2 + 1].x, y2 = segs[i * 2 + 1].y;
			minX = min(min(minX, x), x2);
			maxX = max(max(maxX, x), x2);
			minY = min(min(minY, y), y2);
			maxY = max(max(maxY, y), y2);
		}

		const float pad = halfW + 2.f; // 稍大一点，确保圆帽不裁
		float left = max(0.f, minX - pad);
		float top = max(0.f, minY - pad);
		float right = min(size.x, maxX + pad);
		float bottom = min(size.y, maxY + pad);
		if (right <= left || bottom <= top) return;

		sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
		quad[0] = sf::Vertex(sf::Vector2f(left, top), color);
		quad[1] = sf::Vertex(sf::Vector2f(right, top), color);
		quad[2] = sf::Vertex(sf::Vector2f(left, bottom), color);
		quad[3] = sf::Vertex(sf::Vector2f(right, bottom), color);
		for (int i = 0; i < 4; ++i)
			quad[i].texCoords = quad[i].position;

		sf::RenderStates states;
		states.shader = &m_shader;
		target.draw(quad, states);
	}

private:
    SDFLineRenderer() = default;
    SDFLineRenderer(const SDFLineRenderer&) = delete;
    SDFLineRenderer& operator=(const SDFLineRenderer&) = delete;

    sf::Shader m_shader;    ///< SDF 线段片元着色器
    bool m_ready = false;   ///< 编译是否成功
    bool m_tried = false;   ///< 是否已尝试编译，避免重复失败的编译开销
};

// 编译期校验：着色器内的 SDF_MAX_SEGS 必须与 SDFLineRenderer::kMaxSegs 严格一致，
// 否则 setUniformArray 会越界写入或漏填，导致距离场读取到脏数据（表现为笔迹边缘错乱）。
// 放在 kMaxSegs 定义之后，保证此处已可见该常量。
static_assert(SDF_MAX_SEGS == SDFLineRenderer::kMaxSegs,
    "SDF_MAX_SEGS 必须与 SDFLineRenderer::kMaxSegs 保持一致");

//SDF 线段打包缓冲：把 WriteData 转成着色器需要的端点数组
vector<sf::Glsl::Vec2> g_SDFSegs;
sf::Color g_SDFColor = sf::Color::White;
float g_SDFHalfW = 1.f;

// 当前批次使用的连接/端帽形态（false = 按 SDF_CAP_SCALE 压小端帽，true = 完整圆帽）。
// 之所以用全局状态而不是每条线段各带参数：同一批次的线段被合并成一次 draw，
// 形态只能按批次统一；并且整条笔迹必须保持同一种形态，否则接缝处会再次出现形变。
bool g_SDFRoundCap = false;

/// <summary>
/// 清空当前 SDF 批次，准备收集一组同色同宽的线段。
/// </summary>
static void SDFBatchBegin(const sf::Color& color, float halfW, float alpha)
{
    g_SDFColor = color;
    // alpha 单独缩放：荧光笔整体半透明由这里的 alpha 控制，颜色本身的 alpha 仍参与混合
    g_SDFColor.a = static_cast<uint8_t>(color.a * alpha);
    g_SDFHalfW = halfW;
    g_SDFSegs.clear();
    g_SDFSegs.reserve(SDFLineRenderer::kMaxSegs * 2);
}

/// <summary>
/// 向当前 SDF 批次加入一条线段；批次满时自动冲刷一次。
/// </summary>
static void SDFBatchPush(sf::RenderTarget& target, float x1, float y1, float x2, float y2)
{
    g_SDFSegs.push_back(sf::Glsl::Vec2(x1, y1));
    g_SDFSegs.push_back(sf::Glsl::Vec2(x2, y2));

    if ((int)g_SDFSegs.size() >= SDFLineRenderer::kMaxSegs * 2)
    {
        // 满批自动冲刷必须沿用当前批次的连接形态，
        // 否则长笔迹在第 256 段之后会突然切回圆帽，接缝处重新出现圆形突出
        SDFLineRenderer::Instance().Draw(
            target, g_SDFSegs.data(), (int)g_SDFSegs.size() / 2, g_SDFHalfW, g_SDFColor, 1.f, g_SDFRoundCap);
        g_SDFSegs.clear();
    }
}

/// <summary>
/// 冲刷当前 SDF 批次，把已收集的线段一次性提交绘制。
/// </summary>
/// <param name="target">绘制目标（书写层 / 荧光层 / 临时层）。</param>
/// <param name="roundCap">
/// 连接/端帽形态：默认 false 按文件开头的 SDF_CAP_SCALE 压小端点圆帽，
/// 使相邻线段在连接点平齐、不产生圆形突出；传 true 则退回传统完整圆帽胶囊笔迹。
/// </param>
static void SDFBatchFlush(sf::RenderTarget& target, bool roundCap = false)
{
    if (g_SDFSegs.empty()) return;

    SDFLineRenderer::Instance().Draw(
        target, g_SDFSegs.data(), (int)g_SDFSegs.size() / 2, g_SDFHalfW, g_SDFColor, 1.f, roundCap);
    g_SDFSegs.clear();
}

#pragma endregion

//临时层
RenderTexture WriteTempLayer;
//荧光层
RenderTexture LightLayer;
//书写层
RenderTexture WriteLayer;
//图片层
RenderTexture ImageLayer;
//思维导图层
RenderTexture MindMapLayer;

//选择
#pragma region MyRegion

//是否有选中内容
bool HasChooseRect = false;

// 选中矩形（世界坐标）：左上角与尺寸。
// 之所以内部统一存世界坐标：笔迹 / 图片数据都是世界坐标，命中判定与位移计算
// 全部在世界空间进行才不会被 Scale 放大或缩小；只在对外接口与绘制时做一次换算。
//
// 换算关系（与落笔、绘制保持完全一致）：
//     视口(屏幕) = 世界 * scale + CameraPos * scale
//     世界        = 视口 / scale - CameraPos        （scale = page.Scale / 100）
Vector2i ChoosePos, ChooseSize;

bool ChooseImage = false;
int ChooseImageIndex = -1;

// 拖动状态（世界坐标）：一次拖动期间累积位移，由 FlushChooseDrag() 统一结算。
// 之所以要累积而不立即生效：同一帧内可能先拖动、后点选，两者的坐标语义不同，
// 立即生效会让位移被后一步覆盖，表现为拖动不跟手。
static Vector2i ChoosePendingMove = { 0, 0 };  // 尚未结算的世界位移量
static bool ChooseDragMoved = false;           // 当前是否处于一次拖动中
static Vector2i ChooseDragBasePos = { 0, 0 };  // 本次拖动的命中判定基准矩形（世界）
static Vector2i ChooseDragBaseSize = { 0, 0 }; // 基准矩形尺寸（世界）

// 拖动开始时「锁死」的笔迹索引集合。
// 关键在于拖动期间不再做任何几何判定：只移动这批索引指向的笔迹。
// 否则一旦内容跟着拖动移动，用几何关系重新筛选就会逐帧漂移、
// 把相邻笔迹误纳入，也会因为曲线采样点变化而选不全。
// 外层下标 = page.Data 行下标，内层下标 = 该行中的笔迹下标（集合升序）。
//
// 生命周期：一次拖动就是一次新的锁定（若已有锁则直接复用，见 MoveChooseRect）；
// 松手后集合保留不清空，直到重新框选（SetChooseRect）或重置选择（ResetChoose）。
// 这样「停下来再拖」就不会按新位置重新命中，把选区下方的笔迹一起带走。
static vector<vector<int>> ChooseDragLocked;

// 锁定集合是否有效（true 表示当前选区已经锁定过内容，后续拖动直接复用）
static bool ChooseDragLockValid = false;

static void OffsetWriteData(WriteData& data, int dx, int dy);
// 按当前拖动锁定的索引集合平移笔迹；未锁定时直接返回。
static void OffsetLockedWriteData(vector<vector<WriteData>>& data, int dx, int dy)
{
	if (dx == 0 && dy == 0) return;

	for (size_t row = 0; row < ChooseDragLocked.size() && row < data.size(); row++)
	{
		auto& line = data[row];

		// 行内下标严格升序：从上到下扫描时删除元素不会影响后续下标
		for (int idx : ChooseDragLocked[row])
		{
			if (idx < 0 || idx >= static_cast<int>(line.size())) continue;

			OffsetWriteData(line[idx], dx, dy);
		}
	}
}

/// <summary>
/// 取当前页的世界坐标与视口坐标换算比例。
/// </summary>
/// <returns>缩放系数；非法值（0 或负数）时退化为 1，避免除零。</returns>
static float ChooseScale()
{
	const float scale = GetCurPage().Scale / 100.0f;
	return scale > 0.0001f ? scale : 1.0f;
}

/// <summary>
/// 视口坐标矩形换算为世界坐标矩形（设置选区时使用）。
/// </summary>
/// <param name="pos">矩形左上角（视口坐标）。</param>
/// <param name="size">矩形尺寸（视口坐标）。</param>
/// <param name="worldPos">输出：左上角（世界坐标）。</param>
/// <param name="worldSize">输出：尺寸（世界坐标）。</param>
static void ViewRectToWorldRect(const Vector2i& pos, const Vector2i& size,
	Vector2i& worldPos, Vector2i& worldSize)
{
	const auto& page = GetCurPage();
	const float scale = ChooseScale();

	// 与落笔时 NewData.x = pos / scale - CameraPos 完全同一条换算路径，
	// 避免两条取整路径产生 1px 级的系统性偏移。
	worldPos.x = static_cast<int>(floor(pos.x / scale - page.CameraPos.x));
	worldPos.y = static_cast<int>(floor(pos.y / scale - page.CameraPos.y));

	// +1 为边界包含修正：换算后尺寸向下取整会让最外一圈采样点落在框外。
	worldSize.x = static_cast<int>(ceil(size.x / scale)) + 1;
	worldSize.y = static_cast<int>(ceil(size.y / scale)) + 1;

	// 宽高允许负值（反向拖拽）时统一成「左上角 + 正尺寸」，否则包含判定会全部失败。
	if (worldSize.x < 0) { worldPos.x += worldSize.x; worldSize.x = -worldSize.x; }
	if (worldSize.y < 0) { worldPos.y += worldSize.y; worldSize.y = -worldSize.y; }
}

/// <summary>
/// 视口坐标点换算为世界坐标点。
/// </summary>
/// <param name="v">视口坐标点。</param>
/// <returns>对应的世界坐标点。</returns>
static Vector2i ViewPointToWorld(const Vector2i& v)
{
	const auto& page = GetCurPage();
	const float scale = ChooseScale();

	return Vector2i{
		static_cast<int>(floor(v.x / scale - page.CameraPos.x)),
		static_cast<int>(floor(v.y / scale - page.CameraPos.y))
	};
}

/// <summary>
/// 世界坐标点换算为视口坐标点（图片居中、选框回写时使用）。
/// </summary>
/// <param name="w">世界坐标点。</param>
/// <returns>对应的视口坐标点。</returns>
static Vector2i WorldPointToView(const Vector2i& w)
{
	const auto& page = GetCurPage();
	const float scale = ChooseScale();

	return Vector2i{
		static_cast<int>(lround(w.x * static_cast<double>(scale) + page.CameraPos.x * scale)),
		static_cast<int>(lround(w.y * static_cast<double>(scale) + page.CameraPos.y * scale))
	};
}

/// <summary>
/// 世界坐标矩形换算为视口坐标矩形（绘制选框时使用）。
/// </summary>
/// <param name="worldPos">矩形左上角（世界坐标）。</param>
/// <param name="worldSize">矩形尺寸（世界坐标）。</param>
/// <param name="viewPos">输出：左上角（视口坐标）。</param>
/// <param name="viewSize">输出：尺寸（视口坐标）。</param>
static void WorldRectToViewRect(const Vector2i& worldPos, const Vector2i& worldSize,
	Vector2i& viewPos, Vector2i& viewSize)
{
	viewPos = WorldPointToView(worldPos);

	const float scale = ChooseScale();
	viewSize.x = static_cast<int>(lround(worldSize.x * static_cast<double>(scale)));
	viewSize.y = static_cast<int>(lround(worldSize.y * static_cast<double>(scale)));
}

void SetChooseImage(int Index)
{
	HasChooseRect = true;
	ChoosePos = ChooseSize = { 0,0 };

	// 图片选中时用图片自身的世界尺寸作为选区尺寸、由其世界中心反算左上角，
	// 使选区与图片严格对应；后续移动、删除都直接在世界空间生效。
	auto& page = GetCurPage();
	if (Index >= 0 && Index < static_cast<int>(page.Images.size()))
	{
		const ImageStruct& img = page.Images[Index];
		ChooseSize = { img.w, img.h };
		ChoosePos = { img.pos.x - img.w / 2, img.pos.y - img.h / 2 };
	}

	ChooseImage = true;
	ChooseImageIndex = Index;

	// 点选图片即开始一次新的拖动基准
	ChoosePendingMove = { 0, 0 };
	ChooseDragMoved = false;
	ChooseDragBasePos = ChoosePos;
	ChooseDragBaseSize = ChooseSize;
}

void SetChooseRect(Vector2i Pos, Vector2i Size)
{
	// 入参为视口坐标：先规范化为正尺寸，再统一换算成世界坐标存储，
	// 这样框选后即使拖动或缩放页面，选区仍与内容保持对齐。
	if (Size.x < 0) { Pos.x += Size.x; Size.x = -Size.x; }
	if (Size.y < 0) { Pos.y += Size.y; Size.y = -Size.y; }

	ViewRectToWorldRect(Pos, Size, ChoosePos, ChooseSize);

	// 重新框选意味着用户重新指定了要移动的内容：
	// 必须让上一次的锁定集合失效并复位拖动基准，
	// 否则下一次拖动仍会沿用旧集合，表现为「框了新区域却仍在搬旧内容」。
	ChooseDragLocked.clear();
	ChooseDragLockValid = false;
	ChoosePendingMove = { 0, 0 };
	ChooseDragMoved = false;
	ChooseDragBasePos = ChoosePos;
	ChooseDragBaseSize = ChooseSize;

	// 选中矩形就代表「有选中内容」，否则后续移动/删除会因标记未置位而直接返回
	HasChooseRect = (Size.x > 0 && Size.y > 0);

	// 新框选即新的拖动基准，同时丢弃上一轮尚未结算的位移
	ChoosePendingMove = { 0, 0 };
	ChooseDragMoved = false;
	ChooseDragBasePos = ChoosePos;
	ChooseDragBaseSize = ChooseSize;

	// 框选的是笔迹区域，必须清掉图片选择标记，否则移动/删除会误操作上一次选中的图片。
	ChooseImage = false;
	ChooseImageIndex = -1;
}

void ResetChoose()
{
	HasChooseRect = false;
	ChoosePos = ChooseSize = { 0,0 };

	ChooseImage = false;
	ChooseImageIndex = -1;

	// 复位拖动状态，避免残留位移作用到下一次选择
	ChoosePendingMove = { 0, 0 };
	ChooseDragMoved = false;
	ChooseDragBasePos = { 0, 0 };
	ChooseDragBaseSize = { 0, 0 };

	// 选择状态已被重置，旧的锁定集合不再对应任何内容，必须一并失效
	ChooseDragLocked.clear();
	ChooseDragLockValid = false;
}

/// <summary>
/// 把一条笔迹（含曲线采样点）整体平移。
/// </summary>
/// <param name="data">待平移的笔迹。</param>
/// <param name="dx">横向位移（世界单位）。</param>
/// <param name="dy">纵向位移（世界单位）。</param>
static void OffsetWriteData(WriteData& data, int dx, int dy)
{
	if (dx == 0 && dy == 0) return;

	data.x += dx;  data.y += dy;
	data.x2 += dx; data.y2 += dy;

	// 柳叶笔的起笔点同样要跟随，否则移动后笔锋会错位
	if (data.StartX >= 0) data.StartX += dx;
	if (data.StartY >= 0) data.StartY += dy;

	// 曲线采样点决定实际绘制形状，必须逐点平移，不能只改端点
	for (auto& p : data.CurvePts)
	{
		p.x += dx;
		p.y += dy;
	}
}

/// <summary>
/// 判断一条笔迹是否落在选中矩形内（笔迹完全被矩形包含才算命中）。
/// 之所以要求「完全包含」而不是「相交」：选择框用于整块内容搬迁，
/// 若允许部分相交，跨框笔迹会被切开或重复搬运。
/// </summary>
/// <param name="data">待判定的笔迹。</param>
/// <param name="rx">矩形左上角 X。</param>
/// <param name="ry">矩形左上角 Y。</param>
/// <param name="rw">矩形宽。</param>
/// <param name="rh">矩形高。</param>
/// <returns>笔迹所有采样点都在矩形内返回 true。</returns>
static bool WriteDataInRect(const WriteData& data, int rx, int ry, int rw, int rh)
{
	const float right = static_cast<float>(rx + rw);
	const float bottom = static_cast<float>(ry + rh);

	// 有曲线采样点时以采样点为准（端点可能只是其中一段），否则退化为两端点判定
	auto inside = [&](float x, float y)
		{
			return x >= rx && x <= right && y >= ry && y <= bottom;
		};

	if (!data.CurvePts.empty())
	{
		for (const auto& p : data.CurvePts)
		{
			if (!inside(p.x, p.y)) return false;
		}
		return true;
	}

	return inside(data.x, data.y) && inside(data.x2, data.y2);
}

/// <summary>
/// 把选中内容按世界坐标位移量整体平移（拖动过程中由调用方持续调用）。
/// 参数为位移量而不再是「新的左上角」：世界坐标会随相机与缩放变化，
/// 用绝对位置赋值会把视口坐标混进世界空间，相机一变内容就整体飘走。
/// </summary>
/// <param name="DeltaWorld">本次位移量（世界坐标）。</param>
void MoveChooseRect(Vector2i DeltaWorld)
{
	if (!HasChooseRect) return;
	if (DeltaWorld.x == 0 && DeltaWorld.y == 0) return;

	auto& page = GetCurPage();

	// 每次拖动的命中基准固定为「按下瞬间」的选区：笔迹被平移后已离开原矩形，
	// 若每帧用移动过的矩形去判定，会逐步漏掉还未搬完的内容。
	if (!ChooseDragMoved)
	{
		ChooseDragBasePos = ChoosePos;
		ChooseDragBaseSize = ChooseSize;
		ChooseDragMoved = true;

		// 搬迁属于一次结构性修改，只在拖动开始时入一次撤销栈，
		// 否则拖动期间每帧都会产生一份整页深拷贝。
		UnDoStack node;
		node.Index = -1;
		node.UnDoData.clear();
		node.PageSnapshot = page.Data;
		page.UnDoData.push(move(node));

		// 拖动一开始就把命中的笔迹索引全部锁死，之后只移动这批索引。
		// 只在「当前选区还没有锁定过」时才做筛选：松手后内容已离开原位置，
		// 若再次按新位置重新命中，就会把选区盖住的下方笔迹一起带走。
		// 参与移动的集合一经锁定就保持不变，直到重新框选或重置选择。
		if (!ChooseDragLockValid)
		{
			ChooseDragLocked.clear();
			ChooseDragLocked.resize(page.Data.size());

			for (size_t row = 0; row < page.Data.size(); row++)
			{
				const auto& line = page.Data[row];

				for (size_t i = 0; i < line.size(); i++)
				{
					if (!WriteDataInRect(line[i], ChooseDragBasePos.x, ChooseDragBasePos.y,
						ChooseDragBaseSize.x, ChooseDragBaseSize.y)) continue;

					// 行内下标天然开序，下面按索引平移时无需额外排序
					ChooseDragLocked[row].push_back(static_cast<int>(i));
				}
			}

			ChooseDragLockValid = true;
		}
	}

	// 图片选择：pos 是世界坐标中心点，直接累加世界位移
	if (ChooseImage)
	{
		if (ChooseImageIndex < 0 || ChooseImageIndex >= static_cast<int>(page.Images.size())) return;

		ChoosePendingMove.x += DeltaWorld.x;
		ChoosePendingMove.y += DeltaWorld.y;
		return;
	}

	// 笔迹：只移动拖动开始时锁定的那些索引，不做任何几何判定。
	// 这样即使内容已移出原选区、或相机/缩放在拖动中被改变，
	// 参与移动的集合依旧不变，不会“越拖越多”或“拖着拖着掉内容”。
	OffsetLockedWriteData(page.Data, DeltaWorld.x, DeltaWorld.y);

	// 选区与命中基准同步跟着内容走，保证选框始终框住被拖动的内容
	ChoosePos.x += DeltaWorld.x;
	ChoosePos.y += DeltaWorld.y;
	ChooseDragBasePos = ChoosePos;

	FlushWriteLayer = true;
}

// ============================================================================
// 选区四边缩放
// ============================================================================

/// <summary>
/// 选区缩放命中的边（位掩码）。值为 0 表示没有命中任何边。
/// 之所以拆成位掩码而不是枚举：四角同时命中两条边，用位或表达更自然，
/// 角拖动即可一次改变宽高两个方向。
/// </summary>
enum ChooseEdgeMask
{
	ChooseEdgeNone = 0,
	ChooseEdgeLeft = 1 << 0,
	ChooseEdgeRight = 1 << 1,
	ChooseEdgeTop = 1 << 2,
	ChooseEdgeBottom = 1 << 3,
};

/// <summary>
/// 当前正在缩放的是哪条/哪几条边（0 表示未处于缩放状态）。
/// </summary>
static int ChooseResizeEdge = ChooseEdgeNone;

/// <summary>
/// 缩放开始时记录下来的选区基准（世界坐标）。
/// 缩放期间每帧都用「基准 + 本次累计位移」重算，而不是在上一次结果上叠加：
/// 叠加会累积取整误差，且当宽高被钳制到最小值后无法再反向拉回。
/// </summary>
static Vector2i ChooseResizeBasePos = { 0, 0 };
static Vector2i ChooseResizeBaseSize = { 0, 0 };

/// <summary>
/// 缩放开始时的选区位置与尺寸快照（世界坐标），在整个缩放过程中恒定不变。
/// 与上面的 ChooseResizeBasePos / BaseSize 的区别：后者随拖动逐帧更新，
/// 用于累积位移；本组值是不动的「参照系」，用于换算缩放比例与锚点。
/// 若拿逐帧更新的值当分母，第二次调用起比例恒为 1，笔迹就不再响应缩放。
/// </summary>
static Vector2i ChooseResizeOriginPos = { 0, 0 };
static Vector2i ChooseResizeOriginSize = { 0, 0 };

/// <summary>
/// 缩放开始时锁定的笔迹索引与原始坐标快照。
/// 缩放需要改动每条笔迹的坐标，若在已缩放过的坐标上再次缩放，
/// 会因反复取整而逐渐丢失精度（字号越缩越小、位置越缩越偏）。
/// 因此保存原始副本，每次都以原始坐标按比例重算。
/// </summary>
static vector<vector<WriteData>> ChooseResizeOrigin;

/// <summary>
/// 缩放命中判定的边距（视口像素）。值越大越好点中，但过大会侵占内部拖动区域。
/// </summary>
static int ChooseEdgeHitMargin()
{
	return max(6, static_cast<int>(WindowSize.x / 200.0f));
}

/// <summary>
/// 判断视口坐标点命中了选区的哪几条边。
/// 判定在视口空间进行：选框绘制在视口上，用户看到的位置才是可点击的位置，
/// 若在世界空间判定，缩放页面后边缘命中区域会随 scale 变宽或变窄。
/// </summary>
/// <param name="ViewPos">鼠标位置（视口坐标）。</param>
/// <returns>命中的边位掩码组合，未命中返回 ChooseEdgeNone。</returns>
static int HitChooseEdges(Vector2i ViewPos)
{
	if (!HasChooseRect) return ChooseEdgeNone;
	if (ChooseSize.x <= 0 || ChooseSize.y <= 0) return ChooseEdgeNone;

	Vector2i viewPos, viewSize;
	WorldRectToViewRect(ChoosePos, ChooseSize, viewPos, viewSize);

	const int margin = ChooseEdgeHitMargin();

	const int left = viewPos.x;
	const int right = viewPos.x + viewSize.x;
	const int top = viewPos.y;
	const int bottom = viewPos.y + viewSize.y;

	// 先要求落在选框的外扩矩形内，避免远处点击也去做边缘判定
	if (ViewPos.x < left - margin || ViewPos.x > right + margin) return ChooseEdgeNone;
	if (ViewPos.y < top - margin || ViewPos.y > bottom + margin) return ChooseEdgeNone;

	int mask = ChooseEdgeNone;

	if (abs(ViewPos.x - left) <= margin) mask |= ChooseEdgeLeft;
	else if (abs(ViewPos.x - right) <= margin) mask |= ChooseEdgeRight;

	if (abs(ViewPos.y - top) <= margin) mask |= ChooseEdgeTop;
	else if (abs(ViewPos.y - bottom) <= margin) mask |= ChooseEdgeBottom;

	return mask;
}

/// <summary>
/// 开始一次选区缩放：记录选区与笔迹的原始状态，供缩放过程中反复重算。
/// </summary>
/// <param name="EdgeMask">命中的边（非 0）。</param>
/// <param name="Index">已锁定的笔迹索引集合（按行组织）。</param>
void BeginChooseResize(int EdgeMask, const vector<vector<int>>& Index)
{
	ChooseResizeEdge = EdgeMask;

	ChooseResizeBasePos = ChoosePos;
	ChooseResizeBaseSize = ChooseSize;

	// 记录全程不变的参照系：比例换算与锚点都以它为准
	ChooseResizeOriginPos = ChoosePos;
	ChooseResizeOriginSize = ChooseSize;

	// 保存参与缩放的笔迹原始坐标快照
	auto& page = GetCurPage();
	ChooseResizeOrigin.clear();
	ChooseResizeOrigin.resize(page.Data.size());

	for (size_t row = 0; row < Index.size() && row < page.Data.size(); row++)
	{
		for (int idx : Index[row])
		{
			if (idx < 0 || idx >= static_cast<int>(page.Data[row].size())) continue;

			ChooseResizeOrigin[row].push_back(page.Data[row][idx]);
		}
	}

	// 缩放属于一次结构性修改，只在开始时入一次撤销栈
	UnDoStack node;
	node.Index = -1;
	node.UnDoData.clear();
	node.PageSnapshot = page.Data;
	page.UnDoData.push(move(node));
}

/// <summary>
/// 结束缩放：清空边缘状态与原始快照。
/// 注意保留 ChooseDragLocked / ChooseDragLockValid，
/// 让缩放后的选区仍能继续被整体拖动，且拖动范围与缩放前锁定的是同一批内容。
/// </summary>
void EndChooseResize()
{
	ChooseResizeEdge = ChooseEdgeNone;

	ChooseResizeOrigin.clear();
	ChooseResizeOrigin.shrink_to_fit();
}

/// <summary>
/// 按边缘拖动量缩放选中内容（笔迹或图片）。
/// 仅改变选区的一条边/一个角，另一侧保持不动，符合拖拽边框缩放的直觉。
/// </summary>
/// <param name="DeltaWorld">本轮相对上一次调用的世界位移增量。</param>
void ResizeChooseRect(Vector2i DeltaWorld)
{
	if (!HasChooseRect) return;
	if (ChooseResizeEdge == ChooseEdgeNone) return;
	if (DeltaWorld.x == 0 && DeltaWorld.y == 0) return;

	auto& page = GetCurPage();

	// 由基准矩形 + 累计位移计算新的选区（世界坐标）
	Vector2i newPos = ChooseResizeBasePos;
	Vector2i newSize = ChooseResizeBaseSize;

	if (ChooseResizeEdge & ChooseEdgeLeft)
	{
		newPos.x += DeltaWorld.x;
		newSize.x -= DeltaWorld.x;
	}
	if (ChooseResizeEdge & ChooseEdgeRight)
	{
		newSize.x += DeltaWorld.x;
	}
	if (ChooseResizeEdge & ChooseEdgeTop)
	{
		newPos.y += DeltaWorld.y;
		newSize.y -= DeltaWorld.y;
	}
	if (ChooseResizeEdge & ChooseEdgeBottom)
	{
		newSize.y += DeltaWorld.y;
	}

	// 最小尺寸钳制：避免拖成 0 尺寸后无法再拉回，也防止后续按比例换算时除零
	const int kMinSize = 4;
	if (newSize.x < kMinSize) newSize.x = kMinSize;
	if (newSize.y < kMinSize) newSize.y = kMinSize;

	// 更新基准，使下一次调用传入的增量继续生效
	ChooseResizeBasePos = newPos;
	ChooseResizeBaseSize = newSize;

	// 图片缩放：直接按比例改写图片世界尺寸，位置由「选区中心」保持
	if (ChooseImage)
	{
		if (ChooseImageIndex < 0 || ChooseImageIndex >= static_cast<int>(page.Images.size())) return;

		ImageStruct& img = page.Images[ChooseImageIndex];

		ChoosePos = newPos;
		ChooseSize = newSize;

		img.w = max(1, newSize.x);
		img.h = max(1, newSize.y);

		// pos 是世界坐标中心点：由新的选区坐标反算中心，保证拖动某条边时另一侧不动
		img.pos.x = newPos.x + img.w / 2;
		img.pos.y = newPos.y + img.h / 2;

		FlushImageLayer = true;
		return;
	}

	// 笔迹缩放：以缩放开始时的基准矩形为参照换算比例。
	//
	// 关键：分母必须是「缩放开始时的基准尺寸」，不能用 ChooseSize。
	// 因为 ChooseSize 在每次缩放后都会被写成新尺寸，若拿它当分母，
	// 第二次调用起 kx/ky 恒为 1，表现为「拖了但笔迹不动」。
	const float baseW = static_cast<float>(ChooseResizeOriginSize.x > 0 ? ChooseResizeOriginSize.x : 1);
	const float baseH = static_cast<float>(ChooseResizeOriginSize.y > 0 ? ChooseResizeOriginSize.y : 1);
	const float kx = newSize.x / baseW;
	const float ky = newSize.y / baseH;

	// 锚点必须落在「被拖动的对边」上 —— 这是拖边框缩放的核心语义：
	// 拉左边时右边纹丝不动，拉上边时下边纹丝不动。
	//
	// 之前无条件取左上角作锚点，拖左边/上边时锚点本身随拖动一起移动，
	// 于是映射基准逐帧变化：内容被整体推着走，表现为「坐标算不对、越拉越偏」。
	// 拖右边/下边时左上角恰好就是不动的那条边，所以旧实现在这两个方向看起来正常。
	//
	// 锚点取自「缩放开始时」的基准矩形而非当前选区，避免基准漂移；
	// 不动的那条边的世界坐标在整个缩放过程中恒定：
	//   拖左边 → 锚定右边缘 x = OriginPos.x + OriginSize.x
	//   拖右边 → 锚定左边缘 x = OriginPos.x
	//   拖上边 → 锚定下边缘 y = OriginPos.y + OriginSize.y
	//   拖下边 → 锚定上边缘 y = OriginPos.y
	const float originRight = static_cast<float>(ChooseResizeOriginPos.x + ChooseResizeOriginSize.x);
	const float originBottom = static_cast<float>(ChooseResizeOriginPos.y + ChooseResizeOriginSize.y);

	const float anchorX = (ChooseResizeEdge & ChooseEdgeLeft)
		? originRight
		: static_cast<float>(ChooseResizeOriginPos.x);

	const float anchorY = (ChooseResizeEdge & ChooseEdgeTop)
		? originBottom
		: static_cast<float>(ChooseResizeOriginPos.y);

	for (size_t row = 0; row < ChooseResizeOrigin.size() && row < page.Data.size(); row++)
	{
		if (row >= ChooseDragLocked.size()) break;

		const auto& idxList = ChooseDragLocked[row];
		auto& line = page.Data[row];

		// 快照与索引集合严格一一对应（BeginChooseResize 按相同顺序压入）
		const size_t cnt = min(idxList.size(), ChooseResizeOrigin[row].size());

		for (size_t k = 0; k < cnt; k++)
		{
			const int idx = idxList[k];
			if (idx < 0 || idx >= static_cast<int>(line.size())) continue;

			// 从原始快照取出未缩放过的数据，再按新比例映射到当前选区
			WriteData data = ChooseResizeOrigin[row][k];

			auto mapX = [&](float x) { return anchorX + (x - anchorX) * kx; };
			auto mapY = [&](float y) { return anchorY + (y - anchorY) * ky; };

			data.x = mapX(data.x);
			data.y = mapY(data.y);
			data.x2 = mapX(data.x2);
			data.y2 = mapY(data.y2);

			// 柳叶笔起笔点同样跟随缩放
			if (data.StartX >= 0) data.StartX = static_cast<int>(lround(mapX(static_cast<float>(data.StartX))));
			if (data.StartY >= 0) data.StartY = static_cast<int>(lround(mapY(static_cast<float>(data.StartY))));

			// 曲线采样点决定实际绘制形状，必须逐点缩放
			for (auto& p : data.CurvePts)
			{
				p.x = mapX(p.x);
				p.y = mapY(p.y);
			}

			// 线宽按横纵比例的平均值缩放，保持笔迹相对粗细
			data.w *= (kx + ky) * 0.5f;

			line[idx] = data;
		}
	}

	ChoosePos = newPos;
	ChooseSize = newSize;

	FlushWriteLayer = true;
}

/// <summary>
/// 结算尚未落到数据上的拖动位移（目前仅图片需要：它先累积再统一写回 pos）。
/// 每帧渲染前调用一次，无待结算位移时立即返回。
/// </summary>
void FlushChooseDrag()
{
	if (ChoosePendingMove.x == 0 && ChoosePendingMove.y == 0) return;

	auto& page = GetCurPage();

	if (ChooseImage && ChooseImageIndex >= 0 && ChooseImageIndex < static_cast<int>(page.Images.size()))
	{
		ImageStruct& img = page.Images[ChooseImageIndex];

		// 拖动前先记录原位置，供撤销还原
		if (!ChooseDragMoved)
		{
			UnDoStack node;
			node.Index = -1;
			node.UnDoData.clear();
			node.PageSnapshot = page.Data;
			page.UnDoData.push(move(node));
			ChooseDragMoved = true;
		}

		img.pos.x += ChoosePendingMove.x;
		img.pos.y += ChoosePendingMove.y;

		// 选区按图片世界尺寸反算左上角，避免累积取整误差
		ChoosePos = { img.pos.x - img.w / 2, img.pos.y - img.h / 2 };
		FlushImageLayer = true;
	}

	ChoosePendingMove = { 0, 0 };
}

/// <summary>
/// 结束一次拖动：结算残余位移并把当前选区作为下一次拖动的起点。
/// 这里故意不清空 ChooseDragLocked / ChooseDragLockValid，
/// 让锁定集合在松手后继续有效：下一次拖同一选区时仍只移动这一批内容。
/// 否则松手后内容已离开原位置，再次拖动会按新位置重新判定，
/// 把选区盖住的下方笔迹一并带走（这正是「停下来时把底下的一起带走」的成因）。
/// 锁定只会在重新框选（SetChooseRect）或重置选择（ResetChoose）时失效。
/// </summary>
void EndChooseDrag()
{
	FlushChooseDrag();

	ChooseDragMoved = false;
	ChooseDragBasePos = ChoosePos;
	ChooseDragBaseSize = ChooseSize;
}

void DelChooseRect()
{
	if (!HasChooseRect) return;

	auto& page = GetCurPage();

	// 图片选择：从图片列表中移除该图片（无有效索引时只清空选择状态）
	if (ChooseImage)
	{
		if (ChooseImageIndex >= 0 && ChooseImageIndex < static_cast<int>(page.Images.size()))
		{
			page.Images.erase(page.Images.begin() + ChooseImageIndex);
			FlushImageLayer = true;
		}

		// 图片增删会改变后续下标，删除后统一复位选择，避免残留旧索引指向别的图片
		ResetChoose();
		return;
	}

	// 笔迹选择：按「删除前整页快照」入栈，撤销时整体回填，一次删除 = 一步撤销
	{
		UnDoStack node;
		node.Index = -1;
		node.UnDoData.clear();
		node.PageSnapshot = page.Data;
		page.UnDoData.push(move(node));
	}

	for (auto& row : page.Data)
	{
		row.erase(remove_if(row.begin(), row.end(),
			[&](const WriteData& d)
			{
				// 选区与笔迹此时同为世界坐标，可直接判定，无需再换算
				return WriteDataInRect(d, ChoosePos.x, ChoosePos.y, ChooseSize.x, ChooseSize.y);
			}),
			row.end());
	}

	ResetChoose();
	FlushWriteLayer = true;
}

void CopyChooseRect()
{
	if (!HasChooseRect) return;

	auto& page = GetCurPage();

	// 图片复制：复制一份图片结构（共享同一 IMAGE 纹理句柄），错开少量距离避免完全重叠
	if (ChooseImage)
	{
		if (ChooseImageIndex < 0 || ChooseImageIndex >= static_cast<int>(page.Images.size())) return;

		ImageStruct copy = page.Images[ChooseImageIndex];

		// 错位量按视口像素给出，图片 pos 是世界坐标，必须除以 scale 后再叠加，
		// 否则页面放大时副本会被推得越来越远。
		const int offset = static_cast<int>(max(10, WindowSize.y / 40) / ChooseScale());
		copy.pos.x += offset;
		copy.pos.y += offset;

		page.Images.push_back(move(copy));
		FlushImageLayer = true;

		// 复制后选中新图片，符合「复制即选中副本」的直觉。
		// 选区存世界坐标，直接用新图片的世界中心与尺寸反算左上角即可。
		ChooseImageIndex = static_cast<int>(page.Images.size()) - 1;
		const ImageStruct& created = page.Images[ChooseImageIndex];
		ChooseSize = { created.w, created.h };
		ChoosePos = { created.pos.x - created.w / 2, created.pos.y - created.h / 2 };
		return;
	}

	// 笔迹复制：先收集副本再统一追加，避免边遍历边追加导致迭代器失效/无限复制
	{
		UnDoStack node;
		node.Index = -1;
		node.UnDoData.clear();
		node.PageSnapshot = page.Data;
		page.UnDoData.push(move(node));
	}

	// 错位量按视口像素给出，换算成世界单位后再用于笔迹坐标偏移，
	// 这样不同缩放下副本的视觉错位距离保持一致。
	const int offset = static_cast<int>(max(4, ScreenSize.x / 120) / ChooseScale());

	// 键 = 行下标，值 = 该行所有命中笔迹的副本
	vector<pair<int, vector<WriteData>>> copies;

	// 同时记录「每个副本在追加后所处的行内下标」，复制完成后用它把选区
	// 精确锁定到副本上。不能靠几何判定去反推副本：副本只是比原件平移了
	// offset，两者在选区附近会重叠，几何判定必然把原件一起框进来，
	// 导致复制后拖动/删除会连带操作被复制的原笔迹。
	vector<pair<int, vector<int>>> copyIndices;

	for (int i = 0; i < static_cast<int>(page.Data.size()); i++)
	{
		const auto& row = page.Data[i];
		vector<WriteData> rowCopy;
		vector<int> rowIndex;

		for (const auto& data : row)
		{
			// 选区与笔迹同为世界坐标，可直接判定命中
			if (!WriteDataInRect(data, ChoosePos.x, ChoosePos.y, ChooseSize.x, ChooseSize.y)) continue;

			WriteData item = data;
			OffsetWriteData(item, offset, offset);
			rowCopy.push_back(move(item));

			// 副本按顺序追加到行尾，故第 k 个副本的下标 = 追加前的行长度 + k
			rowIndex.push_back(static_cast<int>(row.size()) + static_cast<int>(rowCopy.size()) - 1);
		}

		if (!rowCopy.empty())
		{
			copies.push_back({ i, move(rowCopy) });
			copyIndices.push_back({ i, move(rowIndex) });
		}
	}

	if (copies.empty()) return;

	for (auto& item : copies)
	{
		// 防御：遍历期间 Data 结构不应变化，但下标越界时直接跳过以免写坏内存
		if (item.first < 0 || item.first >= static_cast<int>(page.Data.size())) continue;

		auto& row = page.Data[item.first];
		row.insert(row.end(), item.second.begin(), item.second.end());
	}

	// 副本相对原内容偏移了一段距离，选择框同步偏移，方便用户继续拖动副本
	ChoosePos.x += offset;
	ChoosePos.y += offset;

	// 关键：把拖动锁定集合直接指向刚生成的副本，而不是等下次拖动再做几何判定。
	// 锁定的生命周期到下一次重新框选/重置选择为止，因此复制结束后：
	//   - 拖动只移动副本，不会带走被复制的原笔迹；
	//   - 删除/缩放同样只作用于副本，符合「复制即选中副本」的直觉。
	ChooseDragLocked.clear();
	ChooseDragLocked.resize(page.Data.size());

	for (const auto& item : copyIndices)
	{
		if (item.first < 0 || item.first >= static_cast<int>(ChooseDragLocked.size())) continue;

		ChooseDragLocked[item.first] = item.second;
	}

	ChooseDragLockValid = true;

	// 副本已落在新位置，同步拖动基准，避免下一次拖动按旧矩形判定
	ChooseDragBasePos = ChoosePos;
	ChooseDragBaseSize = ChooseSize;
	ChoosePendingMove = { 0, 0 };
	ChooseDragMoved = false;

	FlushWriteLayer = true;
}

#pragma endregion

//拓展 -----------------------思维导图/表格
#pragma region MyRegion

//思维导图
#pragma region MyRegion

//思维导图节点数据
vector<MindMap::Node> MindMapNodes;
//当前选中节点编号（决定新子节点挂载到哪个父节点）
int MindMapSelect = -1;
//节点编号计数器
int MindMapNextId = 0;
//思维导图是否已被用户激活（只有点击插件添加后才显示，避免一进页面就自动出现）
bool MindMapActived = false;
//本帧触控是否落在思维导图的 + 按钮上：供书写系统判断是否跳过落笔，避免点击按钮时穿透书写
bool MindMapBtnHit = false;
//本次触控周期内是否曾命中过按钮（粘滞标记）：从按下到抬起期间持续为 true，
//防止按住按钮时坐标轻微漂移导致中途漏屏蔽、进而发生书写穿透。
bool MindMapWasBtnHit = false;
//上一次触控状态：用于在 Update 内部识别「按下的一瞬间」
bool MindMapLastTouch = false;
//请求调色的节点编号：-1 表示无请求；由外部（Tool 层）读取后弹出调色窗口并复位
int MindMapColorRequest = -1;
//「按钮按住中」标记：从命中按钮的那一帧持续到抬手，用于全程抑制底线自动延展。
// 之所以不能用「当帧命中」判断：抬手那一帧命中的是「无」，但 WriteSub 仍可能提交
// 最后一次残留笔迹，从而把底线撑长；用本标记可覆盖到抬起当帧。
bool MindMapBtnHold = false;

//底线动态拓展的动画时长（帧），参照对齐线的缓动表现
static const int MINDMAP_LINE_ANIM = 30;

//内容底部到底线的间隙（父节与底线的美感空隙）
static int MindMapLineGap()
{
	static int g = max(4, WindowSize.y / 90);
	return g;
}
//新节点创建时的初始纵向落点偏移（父项底线 -> 新子项）。
// 说明：这只是「创建瞬间的初值」，真正生效的位置由 MindMapLayoutNode 统一重排。
// 因此该值不再承担「父子呼吸空隙」的职责（那是 MindMapSiblingGap 的活儿），
// 取小值即可，避免初值过大导致首帧位置跳变明显。
static int MindMapRowGap()
{
	static int g = max(6, WindowSize.y / 40);
	return g;
}

//同级兄弟节点之间的最小纵向间距（行间距），同时也决定「父项与子项」的行距。
//
// 关键：这里是整棵树唯一的纵向节奏来源。
// MindMapLayoutNode 中，子项的 minY 只取 parentBottom + MindMapSiblingGap()，
// 因此本值每缩小一点，层与层之间的空隙就整体收紧一点；
// 之前取 WindowSize.y / 16（偏大），导致「子项本身还有子项」时，
// 每层都叠加一次该间距，视觉上纵向空隙迅速累积、显得非常空旷。
// 现收紧到 WindowSize.y / 26，并保留「底线上方内容区」不被压到的下界，
// 使父子、兄弟两层关系都保持紧凑但不拥挤。
static int MindMapSiblingGap()
{
	static int g = max(6, WindowSize.y / 26);
	return g;
}
//连接线「子项一侧」的断开缝隙（世界单位）。
static int MindMapLinkDetach()
{
	static int d = max(10, WindowSize.y / 30);
	return d;
}

//连接线「父项一侧」的断开缝隙（世界单位）。
static int MindMapLinkDetachParent()
{
	static int d = max(10, WindowSize.y / 30);
	return d;
}

//单个节点内容区的默认高度
static int MindMapContentH()
{
	static int h = WindowSize.y / 10;
	return h;
}
//连接线起点相对「父项最后一个按钮（调色按钮）」右缘的额外呼吸空隙（世界单位）。
// 存在的意义：连线必须从三个按钮全部之后起笔，才不会被按钮压在下面；
// 同时保留一小段空隙，避免连线紧贴按钮边缘。
static int MindMapLinkStartPad()
{
	static int p = max(6, WindowSize.y / 60);
	return p;
}

//按钮尺寸与间距的前向声明：
// MindMapBtnZoneW 需要用到它们，但它们的定义在下方（便于按「由外到内」的顺序阅读）。
static int MindMapBtnR();
static int MindMapBtnSep();
static int MindMapDelBtnSep();
static int MindMapColorBtnSep();

//节点「按钮区」占用的总宽度（世界单位）：+ / 删除(-) / 调色 三个圆点按钮，
// 每个直径 2r，相邻圆心间距 r*2 + 对应间距。
// 关键作用：连接线的起点与子节点的横向落点都以「按钮区右缘」为基准，
// 这样按钮区变宽时连接线与子项会自动整体右移，不会被按钮覆盖。
static int MindMapBtnZoneW()
{
	int r = MindMapBtnR();
	// 底线尾 -> 第一个按钮圆心（sep + r），按钮区内部两段间距，最后一颗按钮半径 r
	return MindMapBtnSep() + r + (r * 2 + MindMapDelBtnSep())
		+ (r * 2 + MindMapColorBtnSep()) + r;
}
//底线右端 + 圆形按钮半径
static int MindMapBtnR()
{
	// 在原尺寸基础上缩小 30%（0.7 倍），使按钮更精致、不抢底线视觉重心
	static int r = max(7, (int)(WindowSize.y / 58 * 0.7));
	return r;
}
//「删除(-)」按钮圆心与「调色」按钮圆心之间的横向间距
static int MindMapDelBtnSep()
{
	static int s = max(8, WindowSize.y / 70);
	return s;
}
//+ 按钮圆心与底线右端之间的间距（按钮与底线分离）
static int MindMapBtnSep()
{
	static int s = max(8, WindowSize.y / 70);
	return s;
}
//「调色」按钮圆心与 + 按钮圆心之间的横向间距
static int MindMapColorBtnSep()
{
	static int s = max(8, WindowSize.y / 70);
	return s;
}
//底线在手写内容之后额外保留的收尾长度（让底线比内容略长）
static int MindMapLineTail()
{
	static int t = WindowSize.x / 30;
	return t;
}
//横向层级缩进
static int MindMapIndent()
{
	static int i = WindowSize.x / 10;
	return i;
}
//底线相对内容左右额外延长量（呼吸空间，避免贴边）
static int MindMapLinePad()
{
	static int p = WindowSize.x / 60;
	return p;
}

//按编号查找节点下标，找不到返回 -1
static int MindMapIndexOf(int id)
{
	if (id < 0) return -1;
	for (int i = 0; i < (int)MindMapNodes.size(); i++)
		if (MindMapNodes[i].id == id) return i;
	return -1;
}

//递归收集某节点整棵子树（含自身）的编号
static void MindMapCollectSubtree(int id, vector<int>& out)
{
	int idx = MindMapIndexOf(id);
	if (idx < 0) return;

	out.push_back(id);
	for (int c : MindMapNodes[idx].children)
		MindMapCollectSubtree(c, out);
}

//节点底线的初始长度（保证 + 按钮与底线始终可见、永不消逝）
static int MindMapLineInitW()
{
	static int w = WindowSize.x / 10;
	return w;
}

//推进所有节点底线的缓动动画（lineEase 从当前值逼近目标长度 lineW）。
// 单独抽出成函数：Draw 与 Update 都按「激活态」门控，
// 未激活时（首次激活前 / Clear 之后）若完全不跑缓动，
// 底线会停在半途不再收敛，再次激活绘制时从残值突然续跳。
// 因此无论是否激活，每帧都调用本函数保证动画连续。
static void MindMapUpdateLineEase()
{
	for (auto& n : MindMapNodes)
	{
		// 目标长度与缓动终点不一致时，说明长度需要变化，启动一次缓动
		if ((int)n.lineEase.end != n.lineW)
		{
			n.lineEase.SetAnimation(n.lineW, MINDMAP_LINE_ANIM);
		}

		n.lineEase.UpdateAnimation(XEase::EaseBasic::easeOut, 4);
	}
}

//创建新节点并登记到数组；返回新节点编号
static int MindMapCreateNode(int parent, int x, int y, Color color)
{
	MindMap::Node n;
	n.id = MindMapNextId++;
	n.parent = parent;
	n.x = x;
	n.y = y;
	// 底线给一个初始长度：即使没有手写内容也始终显示底线和 + 按钮。
	// 新节点直接以初始长度作为缓动起点，避免出现从 0 拉到初始值的异常动画。
	n.lineW = MindMapLineInitW();
	n.lineH = MindMapContentH();
	// 内容高度目标与初始高度一致：新节点从「刚好容纳默认内容区」开始，
	// 后续只有用户笔迹纵向超出该下界时才会增长（只增不减）。
	n.lineHTarget = n.lineH;
	n.color = color;
	n.lineEase.SetAnimationStartValue(n.lineW);
	n.lineEase.end = n.lineEase.value;

	int idx = (int)MindMapNodes.size();
	MindMapNodes.push_back(n);

	if (parent >= 0)
	{
		int p = MindMapIndexOf(parent);
		if (p >= 0)
		{
			MindMapNodes[idx].depth = MindMapNodes[p].depth + 1;
			MindMapNodes[p].children.push_back(n.id);
		}
	}
	else
	{
		MindMapNodes[idx].depth = 0;
		MindMapSelect = n.id;
	}

	return n.id;
}

//递归排布节点：子节点统一排在父节点「右侧」，父节点纵向与子节点整体居中。
// 布局分两步：
//   1. 自顶向下：确定每个子节点的横坐标，并让子节点沿纵向依次堆叠；
//   2. 自底向上：把子树占据的纵向包围区回传给父节点，父节点据此把自己的 y
//      对齐到「所有子节点整体的中心」，实现父项永远居中子项。
//parentRight 为父节点底线右端（按钮外侧）的横坐标，parentBottom 为父底线纵坐标；
//outTop/outBottom 回传本子树占据的纵向包围区（含自身及其全部后代）。
static void MindMapLayoutNode(int id, int startY, int& cursorY, int parentRight, int parentBottom,
	int& outTop, int& outBottom)
{
	int idx = MindMapIndexOf(id);
	if (idx < 0) { outTop = outBottom = startY; return; }

	auto& node = MindMapNodes[idx];

	if (node.parent < 0)
	{
		// 根节点固定在起排 Y，横坐标保持创建时的偏左位置
		node.y = startY;
	}
	else
	{
		// 子节点横向：父节点「按钮区右缘」+ 一小段缩进 -> 落在父节点「右侧」。
		// 关键：基准取「按钮区右缘」而非「底线右端」，因为按钮区（+ / 删除 / 调色）
		// 本身就占据了一段横向空间；若以底线右端为基准，按钮区会与子项横向重叠，
		// 从子底线左端出发的连接线也会被按钮压住、视觉上缩成一小截。
		// 以按钮区右缘为基准后，按钮之后的全部元素（子项及其子树）都会整体右移。
		node.x = parentRight + MindMapIndent() / 2;

		// 子节点纵向：从父底线下方开始（父节点「下方」），
		// 多个子节点沿游标依次向下堆叠，保证彼此不重叠。
		//
		// 关键：这里只保证「不压到父底线」——用一个较小的行间距即可。
		// 旧实现用 MindMapRowGap()（父子的起始偏移）作为这里的下限，
		// 结果每个子项都被推离父项一大段；当子项自身还有子项时，
		// 每一层都再叠加一次这个大偏移，空隙迅速累积得非常大。
		//
		// 因此本处（父子行距）与「兄弟堆叠」共用同一个 MindMapSiblingGap()：
		// 它既是「兄弟之间的最小间隔」，也是「父项与子项之间的最小间隔」，
		// 整棵树的纵向节奏由此统一，嵌套多层时不会再逐层放大空隙。
		int minY = parentBottom + MindMapSiblingGap();
		int nodeY = max(cursorY, minY);
		node.y = nodeY;
	}

	// 当前节点「按钮区右缘」，作为其子节点的横向参考点。
	// 注意：用 lineEase.value（缓动后的实际长度）而非 lineW（目标长度），
	// 保证布局基准与屏幕上实际画出的底线/按钮位置一致。
	int myRight = node.x + (int)node.lineEase.value + MindMapBtnZoneW();
	// 当前节点底线纵坐标，作为其子节点的纵向参考点
	int myBottom = node.y + node.lineH + MindMapLineGap();

	// 本子树纵向包围区：初始只含自身（内容顶 -> 底线底）
	int subTop = node.y;
	int subBottom = node.y + node.lineH + MindMapLineGap();

	int nextCursor = node.y + node.lineH;
	for (int c : node.children)
	{
		int childTop = 0, childBottom = 0;
		MindMapLayoutNode(c, startY, nextCursor, myRight, myBottom, childTop, childBottom);
		subTop = min(subTop, childTop);
		subBottom = max(subBottom, childBottom);
	}

	// 自底向上居中：有子节点时，把父节点纵向对齐到「子节点整体中心」。
	// 取子节点包围区中心作为锚点，减去父节点自身内容半高即得父节点 y，
	// 使父节点的内容区在纵向上恰好居中于整组子项。
	if (!node.children.empty())
	{
		int childTop = INT_MAX;
		int childBottom = INT_MIN;
		for (int c : node.children)
		{
			int ci = MindMapIndexOf(c);
			if (ci < 0) continue;
			auto& cn = MindMapNodes[ci];
			childTop = min(childTop, cn.y);
			childBottom = max(childBottom, cn.y + cn.lineH + MindMapLineGap());
		}

		if (childTop != INT_MAX)
		{
			int center = (childTop + childBottom) / 2;
			node.y = center - node.lineH / 2;

			// 根节点不允许被抬到起排线以上，避免顶部溢出画布
			if (node.parent < 0 && node.y < startY) node.y = startY;

			subTop = min(subTop, node.y);
			subBottom = max(subBottom, node.y + node.lineH + MindMapLineGap());
		}
	}

	// 游标推进到本子树最后一个节点底部
	cursorY = nextCursor;
	outTop = subTop;
	outBottom = subBottom;
}

//把「属于某节点包围盒」的笔迹整体平移 (dx, dy)。
// 关键：布局重排会改变节点位置，若不带动手写笔迹，文字会与底线/节点脱节。
//
// 【归属判定：中心点包含，而非包围盒相交】
// 旧实现用「笔迹包围盒与节点包围盒相交」判定归属，这在思维导图场景下是错的：
//   同一层级相邻节点的包围盒纵向只隔一个 MindMapSiblingGap()，而单笔手写
//   笔迹的包围盒会明显超出其所属节点区间；只要某一笔同时压到两个节点的区间，
//   它就会被两个节点同时命中。更关键的是：子节点的横向落点是
//   父按钮区右缘 + 缩进，而父节点横向覆盖到「按钮区右缘」，二者本身就有重叠，
//   于是父项右侧的内容会被判成子节点内容而跟着子项搬走 —— 表现为
//   「父项写的东西新建子项后一半跑到子项去」。
// 现在改为：取笔迹首尾的几何中心，只有中心点落在节点区间内才算属于该节点。
// 中心点在平面内唯一，天然互斥，父子/兄弟不会再重复命中。
//
// 【横向右界：不得外扩按钮区】
// 旧实现把 segR 取到「底线尾 + 按钮区宽度」，理由是"按钮之后的笔迹不属于本节点"。
// 但这个右界恰好等于子节点的横向落点基准（子项 x = 父按钮区右缘 + 缩进），
// 于是父项底线延展后，用户写在延展段 / 紧邻按钮一带的笔迹，中心点会落进
// 「本节点按钮区」与「子节点区间」的公共区域，被判给子节点而跟着搬走 ——
// 表现为「延展区里的东西还是会被搬走」。
// 现在把右界收紧到「底线右端」，只保留一点点笔宽容差，既不吞掉按钮区，
// 也不与子项的横向区间产生重叠，延展段的内容稳定归属父项。
//
// 分组约定：本函数被「按节点分组」调用。详见 MindMapBuildNodeStrokeGroups。
static void MindMapCollectNodeHits(int nodeX, int nodeY, int effW, int lineH,
	vector<pair<int, int>>& outHits)
{
	auto& page = GetCurPage();

	int gap = MindMapLineGap();

	// 当前节点判定区间（世界坐标）
	int segL = nodeX;
	int segR = nodeX + effW + MindMapLineTail();
	int segT = nodeY;
	int segB = nodeY + lineH + gap;

	// 查自身下标，找父节点，算父按钮区右缘
	int selfIdx = -1;
	for (int i = 0; i < (int)MindMapNodes.size(); i++)
	{
		if (MindMapNodes[i].x == nodeX && MindMapNodes[i].y == nodeY)
		{
			selfIdx = i;
			break;
		}
	}

	// 父节点按钮区右缘（横向硬分界线）
	int parentRightEdge = INT_MAX;
	bool hasParent = false;
	if (selfIdx >= 0)
	{
		int pid = MindMapNodes[selfIdx].parent;
		if (pid >= 0)
		{
			int pidx = MindMapIndexOf(pid);
			if (pidx >= 0)
			{
				hasParent = true;
				auto& pn = MindMapNodes[pidx];
				// 与布局基准完全一致：按钮区右缘 = x + lineEase + BtnZoneW
				parentRightEdge = pn.x + (int)pn.lineEase.value + MindMapBtnZoneW();
			}
		}
	}

	for (int i = 0; i < (int)page.Data.size(); i++)
	{
		for (int k = 0; k < (int)page.Data[i].size(); k++)
		{
			auto& d = page.Data[i][k];

			float cx = (d.x + d.x2) * 0.5f;
			float cy = (d.y + d.y2) * 0.5f;

			if (!(d.StartX < 0 && d.StartY < 0))
			{
				cx = (cx + d.StartX) * 0.5f;
				cy = (cy + d.StartY) * 0.5f;
			}

			int px = (int)cx;
			int py = (int)cy;

			bool belongs = false;

			if (hasParent && parentRightEdge != INT_MAX)
			{
				if (px < parentRightEdge)
				{
					// 横向在父按钮区左侧 → 只归父节点
					// 当前如果是子节点，直接跳过
					if (selfIdx >= 0 && MindMapNodes[selfIdx].parent >= 0)
						continue;  // 子节点不抢父左侧的笔迹
					else
						belongs = true;  // 父节点直接收
				}
				else
				{
					// 横向在父按钮区右侧 → 走矩形包含
					belongs = (px >= segL && px <= segR && py >= segT && py <= segB);
				}
			}
			else
			{
				// 根节点：走矩形包含
				belongs = (px >= segL && px <= segR && py >= segT && py <= segB);
			}

			if (belongs)
				outHits.push_back({ i, k });
		}
	}
}

//把一组已命中的笔画（下标为「当前页 Data」索引）整体平移 (offset)。
// 与命中检测分离：增量重排需要先对整棵树做完命中判定、再统一施加位移，
// 否则先移动的笔迹会污染后移动节点的判定基准，产生重复位移。
static void MindMapShiftStrokes(const vector<pair<int, int>>& hits, Vector2i offset)
{
	if (offset.x == 0 && offset.y == 0) return;

	auto& page = GetCurPage();

	for (auto& h : hits)
	{
		// 防御：索引可能因笔画被擦除而失效
		if (h.first < 0 || h.first >= (int)page.Data.size()) continue;
		if (h.second < 0 || h.second >= (int)page.Data[h.first].size()) continue;

		auto& d = page.Data[h.first][h.second];
		d.x += offset.x; d.y += offset.y;
		d.x2 += offset.x; d.y2 += offset.y;
		if (!(d.StartX < 0 && d.StartY < 0))
		{
			d.StartX += offset.x;
			d.StartY += offset.y;
		}

		// 关键：曲线采样点（世界坐标）必须同步平移。
		// 绘制阶段只要 CurvePts 非空就走 SDFBatchPushCurve，完全忽略 x/y 与 x2/y2；
		// 若只平移端点而不动采样点，数据虽然搬走了、画面上仍停在旧位置，
		// 表现为「节点移动时笔迹不跟着动」。与 TableShiftStroke 保持同一口径。
		for (auto& p : d.CurvePts)
		{
			p.x += (float)offset.x;
			p.y += (float)offset.y;
		}
	}
}

//重新计算整棵树位置。
// 与旧实现的关键差异：布局会移动节点，节点包围盒内的手写笔迹必须同步平移，
// 否则重排后文字留在原地、与节点脱节。
//
// 实现要点：把「记录旧几何 -> 重新布局 -> 按包围盒增量搬移笔迹」拆成两步。
//   - MindMapLayoutAll：纯布局，写回节点的 x/y（含子项整体移动）；
//   - MindMapShiftStrokesForDelta：按「新位置 - 旧位置」搬移各节点包围盒内的笔迹。
// 拆分的意义在于 Update 中的「底线延展」也会改变几何，可复用同一套搬移逻辑，
// 无需重复实现包围盒判定。
static void MindMapLayoutAll()
{
	if (MindMapNodes.empty()) return;

	// 找根节点
	int root = -1;
	for (auto& n : MindMapNodes)
		if (n.parent < 0) { root = n.id; break; }

	if (root < 0) return;

	int startY = WindowSize.y / 6;
	int cursor = startY;
	int subTop = 0, subBottom = 0;
	// 根节点无父节点，横/纵参考点传 0 即可（根节点位置由 startY 决定）
	MindMapLayoutNode(root, startY, cursor, 0, 0, subTop, subBottom);
}

// 抹除「指定节点集合」包围盒内的手写笔迹。
static void MindMapEraseStrokes(const vector<int>& ids)
{
	if (ids.empty()) return;

	auto& page = GetCurPage();
	int gap = MindMapLineGap();

	vector<pair<int, int>> hits;

	for (int id : ids)
	{
		int idx = MindMapIndexOf(id);
		if (idx < 0) continue;

		auto& n = MindMapNodes[idx];

		// 父按钮区右缘（当前几何）
		int parentRight = INT_MAX;
		if (n.parent >= 0)
		{
			int pidx = MindMapIndexOf(n.parent);
			if (pidx >= 0)
			{
				auto& pn = MindMapNodes[pidx];
				parentRight = pn.x + (int)pn.lineEase.value + MindMapBtnZoneW();
			}
		}

		int segL = n.x;
		int segR = n.x + (int)n.lineEase.value + MindMapLineTail();
		int segT = n.y;
		int segB = n.y + n.lineH + gap;

		for (int a = 0; a < (int)page.Data.size(); a++)
		{
			for (int b = 0; b < (int)page.Data[a].size(); b++)
			{
				auto& d = page.Data[a][b];

				float cx = (d.x + d.x2) * 0.5f;
				float cy = (d.y + d.y2) * 0.5f;
				if (!(d.StartX < 0 && d.StartY < 0))
				{
					cx = (cx + d.StartX) * 0.5f;
					cy = (cy + d.StartY) * 0.5f;
				}

				int px = (int)cx;
				int py = (int)cy;

				// 父按钮区左侧：子节点不删（保护父项内容）
				if (parentRight != INT_MAX && px < parentRight)
					continue;

				bool inSeg = (px >= segL && px <= segR &&
					py >= segT && py <= segB);

				if (inSeg)
					hits.push_back({ a, b });
			}
		}
	}

	if (hits.empty()) return;

	sort(hits.begin(), hits.end());
	hits.erase(unique(hits.begin(), hits.end()), hits.end());

	// 倒序删除，保证下标有效
	for (int i = (int)hits.size() - 1; i >= 0; i--)
	{
		int a = hits[i].first;
		int b = hits[i].second;

		if (a < 0 || a >= (int)page.Data.size()) continue;
		if (b < 0 || b >= (int)page.Data[a].size()) continue;

		page.Data[a].erase(page.Data[a].begin() + b);
	}
}

// 按「新位置 - 旧位置」把各节点包围盒内的笔迹整体搬移。
static void MindMapShiftStrokesForDelta(const vector<Vector2i>& oldPos,
	const vector<int>& oldEffW,
	const vector<int>& oldLineH)
{
	auto& page = GetCurPage();

	// 计算某个节点在「旧几何」下的父按钮区右缘
	auto ParentRightEdgeOld = [&](int nodeIdx) -> int
		{
			int pid = MindMapNodes[nodeIdx].parent;
			if (pid < 0) return INT_MAX;

			int pidx = MindMapIndexOf(pid);
			if (pidx < 0) return INT_MAX;

			// 在 oldPos / oldEffW 里找父节点对应下标
			for (int j = 0; j < (int)oldPos.size(); j++)
			{
				if (MindMapNodes[pidx].x == oldPos[j].x &&
					MindMapNodes[pidx].y == oldPos[j].y)
				{
					return oldPos[j].x + oldEffW[j] + MindMapBtnZoneW();
				}
			}
			// 兜底：用当前父节点几何
			auto& pn = MindMapNodes[pidx];
			return pn.x + (int)pn.lineEase.value + MindMapBtnZoneW();
		};

	// ---------- 第一遍：收集命中（用旧几何） ----------
	vector<pair<int, int>> hits;
	for (int i = 0; i < (int)MindMapNodes.size(); i++)
	{
		auto& n = MindMapNodes[i];
		int dx = n.x - oldPos[i].x;
		int dy = n.y - oldPos[i].y;
		if (dx == 0 && dy == 0) continue;

		int parentRight = ParentRightEdgeOld(i);

		// 纵向区间取「旧底」与「新底」的并集：
		// 高度增长后节点下移，笔迹可能同时落在旧区间上沿与新区间下沿之间，
		// 只取其中一个会漏搬，故取两者较大者作为下界。
		int segB_old = oldPos[i].y + oldLineH[i] + MindMapLineGap();
		int segB_new = oldPos[i].y + n.lineH + MindMapLineGap();
		int segB = max(segB_old, segB_new);

		int segL = oldPos[i].x;
		int segR = oldPos[i].x + oldEffW[i] + MindMapLineTail();
		int segT = oldPos[i].y;

		for (int a = 0; a < (int)page.Data.size(); a++)
		{
			for (int b = 0; b < (int)page.Data[a].size(); b++)
			{
				auto& d = page.Data[a][b];

				float cx = (d.x + d.x2) * 0.5f;
				float cy = (d.y + d.y2) * 0.5f;
				if (!(d.StartX < 0 && d.StartY < 0))
				{
					cx = (cx + d.StartX) * 0.5f;
					cy = (cy + d.StartY) * 0.5f;
				}

				int px = (int)cx;
				int py = (int)cy;

				bool covered = false;

				if (parentRight != INT_MAX)
				{
					if (px < parentRight)
					{
						// 父按钮区左侧：只归父节点
						if (n.parent >= 0)
							continue;   // 当前是子节点，不抢父左侧笔迹
						covered = true; // 当前是父节点，收下
					}
					else
					{
						covered = (px >= segL && px <= segR &&
							py >= segT && py <= segB);
					}
				}
				else
				{
					// 根节点：自身矩形
					covered = (px >= segL && px <= segR &&
						py >= segT && py <= segB);
				}

				if (covered)
					hits.push_back({ a, b });
			}
		}
	}

	// 去重
	sort(hits.begin(), hits.end());
	hits.erase(unique(hits.begin(), hits.end()), hits.end());

	if (hits.empty()) return;

	// ---------- 第二遍：每个笔画取“最深命中节点”的位移 ----------
	for (auto& h : hits)
	{
		int bestDepth = -1;
		Vector2i bestOffset{ 0, 0 };

		for (int i = 0; i < (int)MindMapNodes.size(); i++)
		{
			auto& n = MindMapNodes[i];
			int dx = n.x - oldPos[i].x;
			int dy = n.y - oldPos[i].y;
			if (dx == 0 && dy == 0) continue;

			int parentRight = ParentRightEdgeOld(i);

			// 与第一遍保持同一口径：纵向区间取旧底与新底的并集
			int segB = max(oldPos[i].y + oldLineH[i] + MindMapLineGap(),
				oldPos[i].y + n.lineH + MindMapLineGap());

			int segL = oldPos[i].x;
			int segR = oldPos[i].x + oldEffW[i] + MindMapLineTail();
			int segT = oldPos[i].y;

			if (h.first < 0 || h.first >= (int)page.Data.size()) continue;
			if (h.second < 0 || h.second >= (int)page.Data[h.first].size()) continue;

			auto& d = page.Data[h.first][h.second];

			float cx = (d.x + d.x2) * 0.5f;
			float cy = (d.y + d.y2) * 0.5f;
			if (!(d.StartX < 0 && d.StartY < 0))
			{
				cx = (cx + d.StartX) * 0.5f;
				cy = (cy + d.StartY) * 0.5f;
			}

			int px = (int)cx;
			int py = (int)cy;

			bool covered = false;
			if (parentRight != INT_MAX)
			{
				if (px < parentRight)
				{
					if (n.parent >= 0) continue;
					covered = true;
				}
				else
				{
					covered = (px >= segL && px <= segR &&
						py >= segT && py <= segB);
				}
			}
			else
			{
				covered = (px >= segL && px <= segR &&
					py >= segT && py <= segB);
			}

			if (covered && n.depth > bestDepth)
			{
				bestDepth = n.depth;
				bestOffset = { dx, dy };
			}
		}

		if (bestDepth >= 0)
		{
			vector<pair<int, int>> one{ h };
			MindMapShiftStrokes(one, bestOffset);
		}
	}
}

//重新计算整棵树位置，并把各节点包围盒内的笔迹同步平移。
static void MindMapRelayout()
{
	if (MindMapNodes.empty()) return;

	// 记录重排前的节点位置、实际底线长度与内容高度（三者同源），
	// 供笔迹搬移计算位移量、命中区间与纵向跨度。
	//
	// 关键：oldLineH 必须在「本帧高度已写入 lineH」之后记录，
	// 而笔迹搬移又是一次性按「新旧几何差值」计算，因此这里额外记录
	// 「本帧高度增长量」到 oldLineH，使搬移区间既能覆盖笔迹旧位置，
	// 也能覆盖其因高度增长后应到达的新位置（取两者并集），避免漏搬。
	vector<Vector2i> oldPos(MindMapNodes.size());
	vector<int> oldEffW(MindMapNodes.size());
	vector<int> oldLineH(MindMapNodes.size());
	for (int i = 0; i < (int)MindMapNodes.size(); i++)
	{
		oldPos[i] = { MindMapNodes[i].x, MindMapNodes[i].y };
		oldEffW[i] = (int)MindMapNodes[i].lineEase.value;
		oldLineH[i] = MindMapNodes[i].lineH;
	}

	MindMapLayoutAll();

	// 按「新位置 - 旧位置」搬移各节点包围盒内的笔迹
	MindMapShiftStrokesForDelta(oldPos, oldEffW, oldLineH);

	// 笔迹被移动后需要整体重绘历史层，否则画布上仍是旧位置的像素
	FlushWriteLayer = true;
}

void MindMap::Reset()
{
	MindMapNodes.clear();
	MindMapSelect = -1;
	MindMapNextId = 0;

	// 建立根节点：横向偏左，纵向中上部
	int x = WindowSize.x / 8;
	int y = WindowSize.y / 6;
	MindMapCreateNode(-1, x, y, User::MainColor);

	// 激活思维导图，此后才允许绘制
	MindMapActived = true;
}

void MindMap::Clear()
{
	MindMapNodes.clear();
	MindMapSelect = -1;
	MindMapNextId = 0;

	// 回到未激活状态：Draw/Update 将不再绘制任何内容，
	// 与画布"擦除全部"的清屏语义保持一致。
	MindMapActived = false;
}

void MindMap::Add()
{
	// 首次添加（用户点击了工具栏"思维导图"）时创建根节点并激活；
	// 激活后 Draw/Update 才会真正生效，未激活时页面不会自动出现思维导图。
	if (!MindMapActived || MindMapNodes.empty())
	{
		MindMap::Reset();
		return;
	}

	// 单实例约束：整张画布只允许存在一个思维导图。
	// 已激活且已存在节点时，再次点击工具栏「思维导图」不应新建第二个根节点，
	// 否则会出现两张互相独立的思维导图（各自有根、各自布局）叠在同一页上。
	// 这里直接弹窗提示并返回，交由用户决定是继续在现有导图上操作还是先删除它。
	//
	// 注意区分两种调用来源：
	//   - 工具栏「思维导图」插件：走本方法，命中此提示；
	//   - 节点上的 + 按钮：走 AddChild()，用于给已有节点追加子项，
	//     语义上是"扩充现有导图"而非"再建一张导图"，因此不受本约束限制。
	Message::ShowMessage("当前页面已存在思维导图，无法重复添加。\n请先删除现有思维导图后再添加。",
		"提示", ICOTYPE_WARNING, { "确定" }, 3, L"MiuBarrd");
	return;
}

int MindMap::AddChild()
{
	// 尚无任何节点（未激活 / 已清屏）时无从挂载子项，直接返回
	if (!MindMapActived || MindMapNodes.empty()) return -1;

	// 挂载到当前选中节点；无有效选中则挂到根节点
	int parentId = MindMapSelect;
	if (MindMapIndexOf(parentId) < 0)
	{
		for (auto& n : MindMapNodes)
			if (n.parent < 0) { parentId = n.id; break; }
	}

	int pIdx = MindMapIndexOf(parentId);
	if (pIdx < 0) return -1;

	auto& parent = MindMapNodes[pIdx];

	// 子节点横坐标按层级缩进
	int x = parent.x + MindMapIndent();
	int y = parent.y + parent.lineH + MindMapRowGap();

	int newId = MindMapCreateNode(parentId, x, y, parent.color);

	// 关键修复：新增子节点后，选中态保持在其父节点上（而非新子节点）。
	// 原因：
	//   1) 用户点「父项 + 」的心理预期是"继续给这个父项加并列子项"，
	//      若把选中态挪到新子项上，连续点击会变成层层嵌套（子 -> 孙 -> 曾孙），
	//      不符合"给同一父项加多个子项"的操作直觉；
	//   2) 旧实现把选中态落到新子项，导致 Update 中"锁定被点父节点长度"的
	//      补偿代码锁错了对象，父项底线仍随 children.size() 增长而自动延展。
	//      虽然底线长度现已与子节点数量解耦，这里仍保持选中态落在父项上，
	//      使行为与长度规则一致、语义清晰。
	MindMapSelect = parentId;

	MindMapRelayout();

	return newId;
}

void MindMap::Del()
{
	if (MindMapNodes.empty()) return;

	int idx = MindMapIndexOf(MindMapSelect);
	if (idx < 0) return;

	// 根节点的删除规则：
	//   只有当整张思维导图「只剩这一个根节点」时才允许删除（并连带清空整张图），
	//   否则保留原有的保护逻辑，避免误删根节点导致整棵子树一起消失。
	if (MindMapNodes[idx].parent < 0)
	{
		if (MindMapNodes.size() != 1) return;

		// 删除唯一根节点等价于清空思维导图：
		// 复位为未激活状态，Draw/Update 将不再绘制任何内容。
		MindMap::Clear();
		return;
	}

	int parentId = MindMapNodes[idx].parent;

	vector<int> delIds;
	MindMapCollectSubtree(MindMapSelect, delIds);

	// 从父节点的 children 列表摘除
	int p = MindMapIndexOf(parentId);
	if (p >= 0)
	{
		auto& ch = MindMapNodes[p].children;
		ch.erase(remove(ch.begin(), ch.end(), MindMapSelect), ch.end());
	}

	// 按编号移除整棵子树（避免边删边导致下标错位）
	for (int id : delIds)
	{
		int i = MindMapIndexOf(id);
		if (i >= 0) MindMapNodes.erase(MindMapNodes.begin() + i);
	}

	MindMapSelect = parentId;
	MindMapRelayout();
}

void MindMap::Update()
{
	// 触控坐标是「屏幕坐标」，而节点存储的是「世界坐标」。
	// 这里把屏幕坐标反变换回世界坐标再做命中检测，
	// 否则平移/缩放画布后，按钮判定仍停留在原位，导致点不到按钮。
	Vector2i screenPos = XMsg::TouchMsg::GetTouchPos();
	bool touching = IsTouching();

	// 尚未激活时（用户从未点过"思维导图"插件），只更新动画，不做交互判定也不绘制。
	// 这样一进页面不会莫名出现一个空白节点。
	//
	// 关键：未激活时也必须推进底线的缓动动画。
	// 原因：Draw 与 Update 都按激活态门控，若此处直接 return，
	// 则在「首次激活前」或「Clear 回到未激活」之后，节点底线的 lineEase
	// 会停在半途不再收敛；等到再次激活绘制时，底线会从残值处突然继续，
	// 表现为动画卡顿/闪跳。这里先跑一次纯动画推进，保证无论是否激活，
	// 缓动状态始终连续、可收敛。
	if (!MindMapActived)
	{
		MindMapBtnHit = false;
		MindMapWasBtnHit = false;

		// 未激活态下仅推进底线缓动（无交互、无命中判定）
		MindMapUpdateLineEase();
		return;
	}

	// 鼠标/触控坐标可能位于窗口外，先做一次合法性检查
	if (screenPos.x < 0 || screenPos.y < 0)
	{
		MindMapBtnHit = false;
	}

	// 只在「按下的一瞬间」触发，避免长按连续添加。
	// 静态状态需保留在函数内部，因此这里用文件级静态变量记录上一次触控状态。
	bool pressed = touching && !MindMapLastTouch;
	MindMapLastTouch = touching;

	// 屏幕坐标 -> 世界坐标（与 Draw 中的 SX/SY 互为逆变换）
	// 约定：屏幕 = 世界 * scale + CameraPos * scale，因此逆变换为
	//       世界 = 屏幕 / scale - CameraPos。
	// 这里用 double 参与中间运算再取整，避免每次缩放后逐级取整导致累积偏移。
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	if (scale <= 0.0001f) return;
	int posX = (int)floor(screenPos.x / (double)scale - pd.CameraPos.x);
	int posY = (int)floor(screenPos.y / (double)scale - pd.CameraPos.y);

	// 命中检测的坐标策略：与 Draw 完全一致地走「世界坐标 -> 屏幕坐标」正变换。
	//
	// 为什么不用「把触控点反变换到世界坐标」：
	//   Draw 里按钮圆心是 SX(a) + sep + r 逐项取整后相加得到的（见 Draw 中 bx），
	//   SX(a) = (int)(a * scale + camX) 有一次向下取整；
	//   而反变换走的是 screen/scale - CameraPos，是另一条取整路径。
	//   两条路径的取整误差在 scale != 1 时方向与大小都不一致，
	//   缩放到非整数倍后判定圆心与视觉圆心系统性错开（表现为「检测位置左偏」）。
	// 现在改为对每个按钮圆心复用与绘制完全相同的表达式与取整顺序，
	// 保证判定点与视觉点逐像素重合。
	(void)posX; (void)posY;

	// 世界坐标 -> 屏幕坐标（与 Draw 中的 SX/SY 严格一致）
	float camX = pd.CameraPos.x * scale;
	float camY = pd.CameraPos.y * scale;
	auto SX = [&](int x) { return (int)(x * scale + camX); };
	auto SY = [&](int y) { return (int)(y * scale + camY); };

	int r = MindMapBtnR();
	int sep = MindMapBtnSep();
	int gap = MindMapLineGap();
	int pad = MindMapLinePad();

	// ② 先做 + 按钮命中检测（每帧都算，不限于按下瞬间）：
	// 目的是把「光标是否落在按钮上」这一信息暴露给书写系统，
	// 使点击按钮时触控不会"穿透"到底层画布留下笔迹。
	//
	// 关键：按钮的视觉位置由 Draw 按「世界坐标 * scale + CameraPos * scale」映射，
	// 因此这里必须按同一变换把按钮圆心换算到屏幕坐标再判定；
	// 若直接用世界坐标比较，缩放后判定位置会与视觉位置错位（点不中按钮）。
	int hoverBtn = -1;
	int hoverDepth = -1;
	int hoverColorBtn = -1;
	int hoverColorDepth = -1;
	int hoverDelBtn = -1;
	int hoverDelDepth = -1;
	{
		// 命中半径在世界下是 r，映射到屏幕后应随 scale 同步放大；
		// 再加 2 像素的固定容差（屏幕单位），兼顾触控手指的接触面积。
		// 这样命中区与按钮的视觉范围在任何缩放级别下都严格对应。
		int hitR = max(2, (int)(r * scale) + 2);
		int hitR2 = hitR * hitR;

		for (auto& n : MindMapNodes)
		{
			// 按钮圆心（屏幕坐标）：复用与 Draw 完全相同的取整顺序，
			// 即先 SX(底线右端) 取整，再加 sep 与 r —— 避免两条取整路径产生偏移。
			int lineY = SY(n.y + n.lineH + gap);
			int x2 = SX(n.x + (int)n.lineEase.value);
			int bx = x2 + sep + r;
			int by = lineY;

			int dx = screenPos.x - bx, dy = screenPos.y - by;
			if (dx * dx + dy * dy <= hitR2 && n.depth > hoverDepth)
			{
				hoverDepth = n.depth;
				hoverBtn = n.id;
			}

			// 调色按钮：位于 + 按钮右侧（相距 r*2 + 色块间距），与 + 按钮等半径
			// 注意：删除(-)按钮与调色按钮已交换位置 —— 调色按钮现在排在
			// 删除按钮之后（更靠右），因此这里与 Draw 中的绘制顺序保持一致。
			int dbx = bx + r * 2 + MindMapDelBtnSep();
			int ddx = screenPos.x - dbx, ddy = screenPos.y - by;
			if (ddx * ddx + ddy * ddy <= hitR2 && n.depth > hoverDelDepth)
			{
				hoverDelDepth = n.depth;
				hoverDelBtn = n.id;
			}

			// 调色按钮：位于删除按钮右侧（相距 r*2 + 色块间距），与 + 按钮等半径
			int cbx = dbx + r * 2 + MindMapColorBtnSep();
			int cdx = screenPos.x - cbx, cdy = screenPos.y - by;
			if (cdx * cdx + cdy * cdy <= hitR2 && n.depth > hoverColorDepth)
			{
				hoverColorDepth = n.depth;
				hoverColorBtn = n.id;
			}
		}
	}

	bool CanAddLineLengh = true;

	// 全局标记：本帧触控是否落在思维导图的 + 按钮 / 调色按钮上。
	// 书写系统（WriteSub）会据此跳过落笔，避免点击按钮时画出多余笔画。
	//
	// 关键：这里用「本次触控周期内是否曾命中过按钮」做**粘滞**标记。
	// 原因：WriteSub 与 MindMap::Update 在同一帧内的执行顺序可能使本帧尚未
	// 计算出命中结果，而手指按下后的一两帧内坐标会轻微漂移、可能短暂移出按钮，
	// 若仅按当帧瞬时命中判定，就会出现「按住按钮拖动时中途漏屏蔽」的书写穿透。
	// 一旦在本次触控周期内命中过按钮，就屏蔽到手指抬起为止，可彻底杜绝穿透。
	bool curHit = (hoverBtn >= 0 || hoverColorBtn >= 0 || hoverDelBtn >= 0);
	if (touching)
	{
		if (curHit) MindMapWasBtnHit = true;
	}
	else
	{
		// 手指抬起：结束本次触控周期，重置粘滞标记
		MindMapWasBtnHit = false;
	}
	MindMapBtnHit = MindMapWasBtnHit;

	// 点击 + 按钮或调色按钮后，本节点底线不应再「自动延展」。
	//
	// 为什么不能只在按下那一帧置 false：
	//   点按钮后弹出色盘或立刻新增子节点，用户手指/鼠标常在按钮上停留或轻微移动，
	//   同一次触控周期内 WriteSub 仍会产生少量笔迹点（WriteDataTemp 非空），
	//   而此前 CanAddLineLengh 只对「按下帧」关闭，后续帧又恢复为 true，
	//   于是这些残留笔迹的包围盒命中了本节点，把 target 撑大 —— 表现为
	//   「一点 + 或选色，底线就自己变长」。
	// 修复：把抑制条件扩展到「本次触控周期内曾命中过按钮」的整个区间。
	bool onBtn = (hoverBtn >= 0 || hoverColorBtn >= 0 || hoverDelBtn >= 0);

	if (pressed)
	{
		// 仅在真正命中按钮时才抑制延展；点在空白处不应影响底线的正常书写延展
		if (onBtn) MindMapBtnHold = true;
	}
	else if (touching && onBtn)
	{
		// 触控仍在按钮上：持续抑制，避免弹窗/新增过程中的残留笔迹撑长底线
		MindMapBtnHold = true;
	}
	// 抬起：结束本次按钮按住周期（下一帧 WriteDataTemp 已被 WriteSub 清空，安全）
	if (!touching) MindMapBtnHold = false;

	// 按钮按住期间（含抬起当帧）一律不延展底线：
	// 让抑制覆盖到「抬手提交残留笔迹」的那一帧，彻底避免点 + 后底线自己变长。
	if (MindMapBtnHold) CanAddLineLengh = false;

	if (pressed)
	{
		if (hoverColorBtn >= 0)
		{
			// 点击调色按钮：只登记「调色请求」，不在此处弹窗。
			// 原因：Update 没有窗口参数，而 ChooseColorWindow 需要 RenderWindow&；
			// 实际弹窗在 Write::Show(window) 中通过 TakeColorRequest() 取出后执行。
			MindMapSelect = hoverColorBtn;
			MindMapColorRequest = hoverColorBtn;
		}
		else if (hoverBtn >= 0)
		{
			// 点击 + 按钮：选中该节点并给它追加一个子节点。
			// 走 AddChild() 而非 Add()：Add() 是工具栏入口，带单实例约束
			// （已存在导图时会弹提示并拒绝），而 + 按钮的语义是扩充现有导图，
			// 必须直接追加子项。
			MindMapSelect = hoverBtn;
			MindMap::AddChild();

			// 注意：这里不再需要"锁定父底线长度"的补偿逻辑。
			// 底线长度已改为只由「初始长度 + 用户真实书写包围盒」决定，
			// 与子节点数量解耦，因此新增子项不会再把父底线撑长。

			// AddChild 内部已保持选中态落在被点击的父节点上（便于连续并列添加），
			// 这里再显式赋一次，确保后续连续点击 + 始终给同一父项加并列子项。
			MindMapSelect = hoverBtn;
		}
		else if (hoverDelBtn >= 0)
		{
			// 点击 - 按钮：删除该节点及其整棵子树（根节点会被 Del 内部保护）。
			// 关键：点击「父项」的 - 按钮时，其旗下全部子项（含孙项）必须一并删除。
			// 做法是先按子树收集要删除的节点编号，再把子树内笔迹抹掉，最后交给 Del()
			// 递归摘除节点 —— 否则节点没了、手写内容仍留在画布上，形成「删除不干净」。
			MindMapSelect = hoverDelBtn;
			{
				vector<int> delIds;
				MindMapCollectSubtree(hoverDelBtn, delIds);
				MindMapEraseStrokes(delIds);
			}
			MindMap::Del();

			// 删除后重建历史书写层，避免已抹除的笔迹仍残留在画布像素上
			FlushWriteLayer = true;
		}
		else
		{
			// 普通点选底线区域：切换选中节点。
			// 同样改到屏幕坐标下判定（与按钮命中口径一致），
			// 避免缩放后「点底线选不中、点空白却选中」的错位。
			int best = -1;
			int bd = -1;
			for (auto& n : MindMapNodes)
			{
				int lx = SX(n.x - pad);
				int ly = SY(n.y - pad);
				int lw = SX(n.x + n.lineW + pad) - lx;
				int lh = SY(n.y + n.lineH + gap + pad) - ly;
				if (screenPos.x >= lx && screenPos.x <= lx + lw &&
					screenPos.y >= ly && screenPos.y <= ly + lh && n.depth > bd)
				{
					bd = n.depth;
					best = n.id;
				}
			}
			if (best >= 0) MindMapSelect = best;
		}
	}

	// 底线动态延展。基础长度恒为初始长度，实时书写时再按「属于该节点的笔迹」
	// 单独延展，避免多个节点互相干扰。
	//
	// 关键修复：底线不再随子节点数量变长。
	// 旧实现为 baseW + children.size() * perChild，导致父节点每新增一个子项，
	// 底线目标长度就增加一段 perChild；又因「长度只增不减」，表现为
	// 「子项变多后，点父项 + 新建子项，父项底线会自动延展」。
	// 现在把长度与 children.size() 解耦，只由初始长度和用户真实笔迹决定。
	// （lineW 为目标长度，lineEase.value 为当前长度，二者由下方缓动衔接。）
	int baseW = MindMapLineInitW();

	// 收集当前「本次书写」的笔迹包围盒（世界坐标）。
	// 注意：不能把所有已落笔笔画都统计进来，否则任一节点的内容都会让所有节点一起延展。
	int writeRight = INT_MIN;
	int writeLeft = INT_MAX;
	int writeTop = INT_MAX;
	int writeBottom = INT_MIN;
	for (auto& d : WriteDataTemp)
	{
		writeLeft = min(writeLeft, (int)min(d.x, d.x2));
		writeRight = max(writeRight, (int)max(d.x, d.x2));
		writeTop = min(writeTop, (int)min(d.y, d.y2));
		writeBottom = max(writeBottom, (int)max(d.y, d.y2));
	}
	const bool hasWrite = !WriteDataTemp.empty();

	// 记录位置与「实际底线长度」的旧快照：用于判断本轮底线是否被延展，
	// 以及延展后按包围盒把子项与笔迹一并搬移。
	vector<Vector2i> oldPos(MindMapNodes.size());
	vector<int> oldEffW(MindMapNodes.size());
	for (int i = 0; i < (int)MindMapNodes.size(); i++)
	{
		oldPos[i] = { MindMapNodes[i].x, MindMapNodes[i].y };
		oldEffW[i] = (int)MindMapNodes[i].lineEase.value;
	}

	if (CanAddLineLengh)
	{
		for (auto& n : MindMapNodes)
		{
			int target = baseW;

			// 只有「当前选中节点」才允许被本笔画延展
			if (n.id == MindMapSelect)
			{
				target += MindMapLinePad();

				if (hasWrite)
				{
					// 当前节点的横向区间（不扩按钮区）
					int segL = n.x;
					int segR = n.x + n.lineW + MindMapLineTail();

					// 纵向区间：内容区到底线
					int contentUp = n.lineH / 2;
					int segT = n.y - contentUp;
					int segB = n.y + n.lineH + gap;

					// 笔迹包围盒与本节点区间相交
					bool inSeg = !(writeRight < segL || writeLeft > segR ||
						writeBottom < segT || writeTop > segB);

					if (inSeg)
					{
						int need = writeRight - n.x + MindMapLineTail();
						if (need > target) target = need;
					}
				}
			}

			// 长度只增不减
			if (target < n.lineW) target = n.lineW;
			n.lineW = target;
		}
	}

	// 内容高度动态延展（纵向自动下移）。
	// 与横向延展对称：当本次书写笔迹的纵向包围盒越过节点「底线」时，
	// 说明用户在这个节点里写的内容已经超出了一行内容的默认高度，
	// 此时把内容区高度 lineHTarget 撑大，使底线与后续兄弟/子项整体向下避让，
	// 表现为「写满一行继续往下写时，导图自动往下长」。
	//
	// 只增不减：与 lineW 一致，避免擦除笔迹后布局突然回缩引起跳动。
	// 亦不参与缓动（高度变化直接作用于布局），因为高度是「避让基准」，
	// 若缓动会让父子间距在动画期间反复微调，观感抖动。
	bool heightDirty = false;
	if (CanAddLineLengh && hasWrite)
	{
		for (auto& n : MindMapNodes)
		{
			// 只有「当前选中节点」才允许被本笔画撑高，避免其他节点误判
			if (n.id != MindMapSelect) continue;

			// 横向仍需落在本节点区间内，否则纵向超出属于别的节点/空白区域
			int segL = n.x;
			int segR = n.x + n.lineW + MindMapLineTail();
			if (writeRight < segL || writeLeft > segR) continue;

			// 只按「笔迹底越过底线的超出量」增量撑高，而不是从头重算整段高度。
			// 原因：若以内容区上沿（y - lineH/2）为基准算「所需总高度」，
			// 会把默认内容高度 MindMapContentH() 也算进去 —— 用户只是往下写一点点，
			// 也会被判成「需要一整屏默认高度」，导致高度暴涨。
			// 这里改为：以当前底线为基准，仅在笔迹底越过底线时才把高度加上超出量。
			//
			// 底线纵坐标 = n.y + n.lineH（与 Draw / MindMapLayoutNode 完全一致）。
			int lineBottom = n.y + n.lineH;
			int overflow = writeBottom + MindMapLineGap() - lineBottom;

			// 只有确实越过底线（overflow > 0）才增长高度；未越过则维持原高度。
			// 高度只增不减，且每次只增加「本次超出的那一点点」，观感更自然。
			if (overflow > 0)
			{
				n.lineHTarget = max(n.lineHTarget, n.lineH + overflow);
				heightDirty = true;
			}
		}
	}

	// 把纵向目标高度回写到 lineH（本帧立即生效），并标记需要重排：
	// 高度变大后布局基准（底线纵坐标）会下移，必须触发 MindMapRelayout，
	// 否则子项/笔迹不会跟着往下避让。
	for (auto& n : MindMapNodes)
	{
		if (n.lineHTarget > n.lineH)
		{
			n.lineH = n.lineHTarget;
			heightDirty = true;
		}
	}

	// 底线动态拓展：以缓动方式逼近各节点的目标长度（参照对齐线的动画逻辑）。
	// 关键：lineEase.value 才是「当前实际长度」，lineW 是目标长度。
	// 这里复用 MindMapUpdateLineEase()，与未激活分支走同一套推进逻辑，
	// 保证「激活 / 未激活」两种状态下的动画行为完全一致、状态连续。
	MindMapUpdateLineEase();

	// 底线延展后，父项「按钮区右缘」右移，子项及其子树必须整体右移；
	// 否则子项会被父项变长后的底线/按钮压住，连接线跨度也会被压缩。
	//
	// 关键：这里按「布局基准」而不是「缓动值」判断是否需要重排。
	// 布局里子节点 x 取自父节点 lineEase.value（当前长度），缓动每帧都在变，
	// 若按缓动值逐帧重排，会变成每帧都在微调子项位置（抖动且开销大）。
	// 因此只在「目标长度」发生实质变化时才重排一次，重排时布局自动读取
	// 当时的 lineEase.value，子项会平滑地跟着父项底线一起右移。
	bool layoutDirty = false;
	for (int i = 0; i < (int)MindMapNodes.size(); i++)
	{
		if (MindMapNodes[i].lineW != oldEffW[i] && MindMapNodes[i].lineW != MindMapLineInitW())
		{
			layoutDirty = true;
			break;
		}
	}

	// 纵向高度变化同样会改变布局基准（底线纵坐标下移），
	// 必须触发重排，否则子项/笔迹不会跟着往下避让。
	if (heightDirty) layoutDirty = true;

	// 底线变化会改变子项落点：重排（同时按包围盒搬移笔迹）。
	// 注意：重排只做一次，避免与缓动同频抖动；笔迹搬移在重排内部完成，
	// 因此「父项写字 -> 底线自动延展 -> 子项与笔迹一起右移」形成完整闭环。
	if (layoutDirty) MindMapRelayout();
}

bool MindMap::IsBtnHit()
{
	return MindMapBtnHit;
}

int MindMap::TakeColorRequest()
{
	// 取出后立即复位：同一次点击只应触发一次调色窗口
	int id = MindMapColorRequest;
	MindMapColorRequest = -1;
	return id;
}

void MindMap::Draw(RenderTarget& dest)
{
	// 未激活（用户还没点过"思维导图"）时不绘制，避免自动出现
	if (!MindMapActived) return;

	if (MindMapNodes.empty()) return;

	int r = MindMapBtnR();
	int sep = MindMapBtnSep();
	int gap = MindMapLineGap();
	int lw = max(2, WindowSize.y / 260);

	// 坐标变换：与笔画一致，世界坐标经 CameraPos 平移、Scale 缩放后落到屏幕，
	// 这样平移/缩放画布时思维导图会跟随移动，不会"钉死"在屏幕上。
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	float camX = pd.CameraPos.x * scale;
	float camY = pd.CameraPos.y * scale;

	// 世界坐标 -> 屏幕坐标
	auto SX = [&](int x) { return (int)(x * scale + camX); };
	auto SY = [&](int y) { return (int)(y * scale + camY); };

	// 每帧直接绘制到目标，避免离屏图层的脏标记导致内容只显示一帧就消失
	// ① 先画父子连接线（颜色取父节点，完全不透明）
	// 样式（单条平滑曲线，无竖线）：
	// 默认以一条三次贝塞尔从「父节点按钮之后」连到「子底线头（左端）」上方；
	// 当父项只有一个子项、或父子底线纵向重合（同一 y）时，改用一条水平实线直连，
	// 使「一对一」与「同层平铺」这两种简单情形呈现更干净、更符合直觉的直线连接。
	//
	// 控制点的取法决定了曲线的观感：
	//   - 第一个控制点排在父端右侧、纵向基本不抬升，使出笔方向贴近水平，起步平缓；
	//   - 第二个控制点排在子端左侧、纵向基本不抬升，使收笔方向同样贴近水平，落笔平缓；
	//   - 两控制点横向分处两端、纵向差被刻意压小，使整条曲线呈现"平滑 S 形"，
	//     而不是旧实现那种中段过陡、近似对角的折线感。
	//
	// 父端起点：定位到「父项右侧全部按钮之后」，保证连线不从按钮中间穿出；
	// 子端终点：相对子底线左端上移 detachC，与子项留出明显空隙。
	XGraph::LineShape::SetLineWidth(lw);
	for (auto& n : MindMapNodes)
	{
		// 父节点起点：位于父项「三个按钮全部之后」（+ / 删除(-) / 调色）再留一段空隙。
		// 底线尾 = n.x + lineEase.value；按钮区总宽度由 MindMapBtnZoneW() 统一给出，
		// 这样按钮尺寸 / 间距调整时起点会自动跟着右移，不会压在按钮上。
		//
		// 与之配套：子节点的横向落点同样以「按钮区右缘」为基准
		// （见 MindMapLayoutNode 中子节点 x 的计算），因此按钮区变宽时
		// 子项会整体右移，连接线始终有完整跨度，不会被压成"指向箭头"。
		int pTail = n.x + (int)n.lineEase.value;
		int afterBtn = pTail + MindMapBtnZoneW() + MindMapLinkStartPad();
		int px = SX(afterBtn);
		int py = SY(n.y + n.lineH + gap);

		for (int c : n.children)
		{
			int ci = MindMapIndexOf(c);
			if (ci < 0) continue;

			auto& child = MindMapNodes[ci];

			// 子节点底线「头」（左端）作为终点
			int cx = SX(child.x);
			int cy = SY(child.y + child.lineH + gap);

			// 连线使用完全不透明的父节点颜色
			Color lc = n.color;
			lc.a = 255;
			XGraph::SetColor(lc);

			// 子端断开：终点在子底线左端上方止步，缝隙随缩放同步缩放。
			int detachC = max(3, (int)(MindMapLinkDetach() * scale));

			// 实线判定：父项只有一个子项，或父子底线纵向几乎重合（同一 y）时，
			// 直接用一条水平实线连接，简洁直观。
			// 用屏幕坐标下的纵向差做判定，并给一点容差，避免取整误差导致漏判。
			bool straightLine = (n.children.size() == 1) || (abs(cy - py) <= max(2, (int)(4 * scale)));

			if (straightLine)
			{
				// 水平实线：从父端按钮之后直连到子底线左端（略上移 detachC 留缝）
				XGraph::LineShape::Line((float)px, (float)py, (float)cx, (float)(cy - detachC), dest);
				continue;
			}

			float x0 = (float)px;
			float y0 = (float)py;
			float x3 = (float)cx;
			float y3 = (float)(cy - detachC);

			// 采样点数：足够密以保证曲线平滑，又不至于在极端缩放时产生过多 draw call
			const int SEG = 32;

			// 控制点横向推进量：取水平跨度的 0.55 倍，使曲线腰部过渡更舒展、不易自交。
			float hSpan = (float)abs(cx - px);
			float ctrl = hSpan * 0.55f;
			if (ctrl < 1.0f) ctrl = 1.0f;

			// 控制点纵向位置：贴着两端（各取纵向差的 1/5），让两端切线更接近水平，
			// 从而形成"起笔平缓 - 中段平滑上扬 - 收笔平缓"的柔和 S 形，
			// 相比旧实现的 1/3 取值，中段腰部的拐折明显更缓、更美观。
			float c1x = x0 + ctrl;
			float c1y = y0 + (y3 - y0) * 0.2f;
			float c2x = x3 - ctrl;
			float c2y = y3 - (y3 - y0) * 0.2f;

			// 三次贝塞尔单点求值：P0/P3 为端点，P1/P2 为控制点
			auto CubicAt = [](float p0, float p1, float p2, float p3, float t)
				{
					float mt = 1.0f - t;
					return mt * mt * mt * p0
						+ 3.0f * mt * mt * t * p1
						+ 3.0f * mt * t * t * p2
						+ t * t * t * p3;
				};

			// 逐段采样绘制这条单段三次贝塞尔（全程无竖直/水平直段）
			float lastX = x0;
			float lastY = y0;

			for (int s = 1; s <= SEG; ++s)
			{
				float t = (float)s / SEG;
				float nx = CubicAt(x0, c1x, c2x, x3, t);
				float ny = CubicAt(y0, c1y, c2y, y3, t);
				XGraph::LineShape::Line(lastX, lastY, nx, ny, dest);
				lastX = nx; lastY = ny;
			}
		}
	}

	// ② 再画每个节点：底线 + 右端圆形按钮 + 加号
	for (auto& n : MindMapNodes)
	{
		int lineY = SY(n.y + n.lineH + gap);
		int x1 = SX(n.x);
		int x2 = SX(n.x + (int)n.lineEase.value);

		// 永不消逝的底线（固定颜色）
		XGraph::SetColor(n.color);
		XGraph::LineShape::SetLineWidth(lw);
		XGraph::LineShape::Line(x1, lineY, x2, lineY, dest);

		// + 按钮：与底线分离，位于底线右端再向右 sep 处，半径更小
		int bx = x2 + sep + r;
		int by = lineY;
		XGraph::SetFillColor(n.color);
		XGraph::CircleShape::FillCircle_WithoutBorder(bx, by, r, dest);

		// 圆上的白色加号
		int arm = (int)(r * 0.5f);
		int aw = max(2, lw);
		XGraph::SetColor(Color::White);
		XGraph::LineShape::SetLineWidth(aw);
		XGraph::LineShape::Line(bx - arm, by, bx + arm, by, dest);
		XGraph::LineShape::Line(bx, by - arm, bx, by + arm, dest);

		// 删除(-)按钮：位于 + 按钮右侧，圆形背景 + 深色减号，用于删除该节点及其子树
		// 注意：本按钮与调色按钮已交换位置 —— 现在删除按钮排在 + 之后、调色之前。
		int dbx = bx + r * 2 + MindMapDelBtnSep();
		int dby = by;
		XGraph::SetFillColor(Color(240, 240, 240));
		XGraph::CircleShape::FillCircle_WithoutBorder(dbx, dby, r, dest);
		// 圆上的减号：使用 Color(30,30,30) 深色显示，保证在浅色按钮底上清晰可辨
		XGraph::SetColor(Color(30, 30, 30));
		XGraph::LineShape::SetLineWidth(aw);
		XGraph::LineShape::Line(dbx - arm, dby, dbx + arm, dby, dest);

		// 调色按钮：位于删除按钮右侧，圆形背景 + 中心色块，用于自定义该节点颜色
		int cbx = dbx + r * 2 + MindMapColorBtnSep();
		int cby = by;
		XGraph::SetFillColor(Color(240, 240, 240));
		XGraph::CircleShape::FillCircle_WithoutBorder(cbx, cby, r, dest);
		// 中心色块填充当前节点颜色，直观表示该节点的配色
		XGraph::SetFillColor(n.color);
		XGraph::CircleShape::FillCircle_WithoutBorder(cbx, cby, max(2, r - max(2, lw)), dest);
	}
}

#pragma endregion

//表格
#pragma region MyRegion

//单行的默认高度（世界单位）。仅作为「新增行」的初始高度，
// 实际高度保存在 TableRowHeights 中并可被书写内容动态撑高。
static int TableRowH()
{
	static int h = max(24, WindowSize.y / 12);
	return h;
}

//单列的默认宽度（世界单位）。与 TableRowH 同理，实际宽度见 TableColWidths。
static int TableColW()
{
	static int w = max(40, WindowSize.x / 10);
	return w;
}

/// <summary>
/// 单张表格的全部状态（原来是一组全局变量，改为结构体以支持同一页面多张表格）。
/// 每张表格拥有独立的左上角坐标、行列数量与行列尺寸数组，
/// 互不影响地独立增删行列与动态撑开。
/// </summary>
struct TableNode
{
	int X = 0;                      /// 表格左上角横坐标（世界坐标）
	int Y = 0;                      /// 表格左上角纵坐标（世界坐标）
	int Rows = 3;                   /// 行数量（含表头行，行 0 承担表头职责）
	int Cols = 3;                   /// 列数量（含表头列，列 0 承担表头职责）
	vector<int> RowHeights;         /// 各行实际高度（世界单位），可被书写内容撑高
	vector<int> ColWidths;          /// 各列实际宽度（世界单位），可被书写内容撑宽
};

//同一页面上的所有表格（按添加顺序）。空表示当前页没有表格。
// 需求变更：不再限制「每页只允许一张表格」，改为允许多张表格共存于同一页。
static vector<TableNode> TableNodes;

//当前参与「动态撑开 / 动态增删」等交互的表格下标。
// 多表格共存后必须明确操作对象，避免一张表的笔迹把另一张表的行列撑大。
static int TableActIdx = -1;

//取当前激活表格；无激活表格时返回 nullptr
static TableNode* CurTable()
{
	if (TableActIdx < 0 || TableActIdx >= (int)TableNodes.size()) return nullptr;
	return &TableNodes[TableActIdx];
}

//把行列尺寸数组补齐到当前行列数，并夹紧非法值（<=0 时回落默认尺寸）
static void TableEnsureSize(TableNode& t)
{
	if ((int)t.RowHeights.size() != t.Rows)
		t.RowHeights.resize(t.Rows, TableRowH());
	if ((int)t.ColWidths.size() != t.Cols)
		t.ColWidths.resize(t.Cols, TableColW());

	for (auto& h : t.RowHeights)
		if (h < TableRowH()) h = TableRowH();
	for (auto& w : t.ColWidths)
		if (w < TableColW()) w = TableColW();
}

//第 row 行的上边界纵坐标（世界坐标），累加前面各行高度得到
static int TableRowTop(TableNode& t, int row)
{
	TableEnsureSize(t);
	int y = t.Y;
	for (int i = 0; i < row && i < (int)t.RowHeights.size(); i++) y += t.RowHeights[i];
	return y;
}

//第 col 列的左边界横坐标（世界坐标），累加前面各列宽度得到
static int TableColLeft(TableNode& t, int col)
{
	TableEnsureSize(t);
	int x = t.X;
	for (int i = 0; i < col && i < (int)t.ColWidths.size(); i++) x += t.ColWidths[i];
	return x;
}

//第 row 行的实际高度
static int TableRowSize(TableNode& t, int row)
{
	TableEnsureSize(t);
	if (row < 0 || row >= (int)t.RowHeights.size()) return TableRowH();
	return t.RowHeights[row];
}

//第 col 列的实际宽度
static int TableColSize(TableNode& t, int col)
{
	TableEnsureSize(t);
	if (col < 0 || col >= (int)t.ColWidths.size()) return TableColW();
	return t.ColWidths[col];
}

//+ / - 圆形按钮半径（世界单位）。取单元格短边的比例并夹紧，
// 保证在小屏/大屏下按钮都不会盖住整个单元格。
static int TableBtnR()
{
	int cell = min(TableRowH(), TableColW());
	static int r = max(6, (int)(cell * 0.16));
	return r;
}

//表格是否处于激活状态（当前页至少存在一张表格）。
// 多表格改造后它只表示「有表格可交互」，具体操作对象由 TableActIdx 指明。
static bool TableActived = false;

//- 按钮圆心相对单元格「右上角」的内缩像素数：
// 需求要求 - 号位于单元格内部右上角，内缩量取半径 + 少量呼吸空间。
static int TableBtnInset()
{
	static int in = max(3, TableBtnR() / 3);
	return in;
}

//本帧触控是否落在表格按钮上（供书写系统跳过落笔）
static bool TableBtnHit = false;
//本次触控周期内是否曾命中过按钮（粘滞标记，防按住时坐标漂移导致穿透）
static bool TableWasBtnHit = false;
//上一次触控状态：用于识别"按下的一瞬间"
static bool TableLastTouch = false;
//「按钮按住中」标记：从命中按钮持续到抬手，防止残留笔迹影响后续判定
static bool TableBtnHold = false;
//本次触控是否起始于表格区域内部：用于防止点击按钮时触控穿透到画布留下笔迹
static bool TableAreaHold = false;

// --- 动态拓展用的笔迹搬移函数（前向声明） ---
// 定义位于 TableAutoExpand 之后：先声明以便表格更新流程调用。
static void TableShiftStrokesBelowY(int boundaryY, int dy);
static void TableShiftStrokesRightOfX(int boundaryX, int dx);
static void TableShiftAllStrokes(int dx, int dy);
static void TableEraseNode(int idx);

//按「行、列」计算单元格左上角（世界坐标）。
// 改用累加前缀尺寸：行的高度/列的宽度可被书写内容撑大，不再等距。
static Vector2i TableCellPos(TableNode& t, int row, int col)
{
	return { TableColLeft(t, col), TableRowTop(t, row) };
}

//整张表格的纵向下边界（世界坐标）
static int TableBottom(TableNode& t)
{
	TableEnsureSize(t);

	int y = t.Y;
	for (auto& h : t.RowHeights) y += h;
	return y;
}

//整张表格的横向右边界（世界坐标）
static int TableRight(TableNode& t)
{
	TableEnsureSize(t);

	int x = t.X;
	for (auto& w : t.ColWidths) x += w;
	return x;
}

//把表格整体夹回画布可见范围：新增行列后表格可能右/下溢出，
// 这里只在越界时整体平移，保证用户始终能看到 + 按钮。
static void TableClampToView(TableNode& t)
{
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	if (scale <= 0.0001f) return;

	// 视口在世界坐标下的右/下边界（屏幕 -> 世界）
	int viewRight = (int)(WindowSize.x / scale) - pd.CameraPos.x;
	int viewBottom = (int)(WindowSize.y / scale) - pd.CameraPos.y;

	// 只保证表格左/上边界不被推出画面之外的负方向
	if (t.X < 0) t.X = 0;
	if (t.Y < 0) t.Y = 0;

	// 右/下溢出时整体回拉，留出按钮所在的一点余量
	int overR = TableRight(t) - viewRight;
	if (overR > 0) t.X -= overR;
	int overB = TableBottom(t) - viewBottom;
	if (overB > 0) t.Y -= overB;

	if (t.X < 0) t.X = 0;
	if (t.Y < 0) t.Y = 0;
}

//把一段笔迹整体平移 (dx, dy)（世界坐标），四个端点与柳叶笔起点都要跟着走
static void TableShiftStroke(WriteData& d, int dx, int dy)
{
	d.x += dx; d.y += dy;
	d.x2 += dx; d.y2 += dy;

	// 柳叶笔用 StartX/StartY 记录起始点，负值表示未使用
	if (!(d.StartX < 0 && d.StartY < 0))
	{
		d.StartX += dx;
		d.StartY += dy;
	}

	// 曲线采样点（世界坐标）同样需要平移，否则 SDF 绘制仍走旧位置
	for (auto& p : d.CurvePts)
	{
		p.x += (float)dx;
		p.y += (float)dy;
	}
}

//判断一段笔迹的几何中心是否落在指定矩形内（世界坐标）。
// 与思维导图一致采用「中心点归属」而非包围盒相交：
// 中心点在平面内唯一，相邻单元格不会重复命中同一条笔迹。
static bool TableStrokeInRect(const WriteData& d, int l, int t, int r, int b, int tolPx)
{
	float cx = (d.x + d.x2) * 0.5f;
	float cy = (d.y + d.y2) * 0.5f;

	// 柳叶笔的 StartX/StartY 参与中心点计算，避免大面积填充笔迹中心偏移
	if (!(d.StartX < 0 && d.StartY < 0))
	{
		cx = (cx + d.StartX) * 0.5f;
		cy = (cy + d.StartY) * 0.5f;
	}

	return (cx >= l - tolPx && cx <= r + tolPx &&
		cy >= t - tolPx && cy <= b + tolPx);
}

//收集「指定矩形区域」内的笔迹下标（按当前页 Data 索引）。
static void TableCollectHitsInRect(int l, int t, int r, int b, vector<pair<int, int>>& outHits)
{
	auto& page = GetCurPage();

	// 容差取笔宽量级：手写笔画的中心点常落在单元格边界附近，
	// 完全不外扩会漏删「压线」的内容。
	int tol = max(4, Tool::PenSize);
	for (int a = 0; a < (int)page.Data.size(); a++)
	{
		for (int k = 0; k < (int)page.Data[a].size(); k++)
		{
			if (TableStrokeInRect(page.Data[a][k], l, t, r, b, tol))
				outHits.push_back({ a, k });
		}
	}
}

//删除一组笔迹（下标需按行/列升序），内部倒序删除保证下标有效
static void TableDeleteStrokes(vector<pair<int, int>>& hits)
{
	if (hits.empty()) return;

	sort(hits.begin(), hits.end());
	hits.erase(unique(hits.begin(), hits.end()), hits.end());

	auto& page = GetCurPage();

	// 倒序删除：先删后面的元素，前面元素下标不受影响
	for (int i = (int)hits.size() - 1; i >= 0; i--)
	{
		int a = hits[i].first;
		int b = hits[i].second;

		if (a < 0 || a >= (int)page.Data.size()) continue;
		if (b < 0 || b >= (int)page.Data[a].size()) continue;

		page.Data[a].erase(page.Data[a].begin() + b);
	}
}

//把「第 col 列右侧」全部笔迹整体左移一个列宽。
// 用于删除中间列后右侧单元格内容跟着左移，保持「表格与内容对齐」。
static void TableShiftStrokesLeftOfCol(TableNode& t, int col)
{
	if (col < 0 || col >= t.Cols) return;

	auto& page = GetCurPage();

	int boundaryL = TableColLeft(t, col);
	int boundaryR = boundaryL + TableColSize(t, col);
	int tol = max(4, Tool::PenSize);

	for (int a = 0; a < (int)page.Data.size(); a++)
	{
		for (int k = 0; k < (int)page.Data[a].size(); k++)
		{
			// 只搬动「完全位于被删列右侧」的笔迹，被删列本身已在上一步删除
			if (TableStrokeInRect(page.Data[a][k], boundaryR, INT_MIN / 4, INT_MAX / 4, INT_MAX / 4, -tol))
				continue;

			auto& d = page.Data[a][k];

			float cx = (d.x + d.x2) * 0.5f;
			if (!(d.StartX < 0 && d.StartY < 0)) cx = (cx + d.StartX) * 0.5f;

			if ((int)cx >= boundaryR - tol)
				TableShiftStroke(d, -TableColSize(t, col), 0);
		}
	}
}

//把「第 row 行下方」全部笔迹整体上移一个行高（删除中间行后的同列上移）
static void TableShiftStrokesAboveRow(TableNode& t, int row)
{
	if (row < 0 || row >= t.Rows) return;

	auto& page = GetCurPage();

	// 使用该行的「实际高度」作为位移量：行高可能已被书写内容撑大，
	// 若仍按默认高度搬移，下方内容会与网格错位。
	int rowH = TableRowSize(t, row);
	int boundaryT = TableRowTop(t, row);
	int boundaryB = boundaryT + rowH;
	int tol = max(4, Tool::PenSize);

	for (int a = 0; a < (int)page.Data.size(); a++)
	{
		for (int k = 0; k < (int)page.Data[a].size(); k++)
		{
			auto& d = page.Data[a][k];

			float cy = (d.y + d.y2) * 0.5f;
			if (!(d.StartX < 0 && d.StartY < 0)) cy = (cy + d.StartY) * 0.5f;

			if ((int)cy >= boundaryB - tol)
				TableShiftStroke(d, 0, -rowH);
		}
	}
}

//删除指定列（连带删除该列内笔迹，并把右侧内容左移对齐）
// idx 为该表格在 TableNodes 中的下标：删到只剩一列时整表移除，需要按下标从容器中摘除。
static void TableRemoveCol(int idx, int col)
{
	if (idx < 0 || idx >= (int)TableNodes.size()) return;
	TableNode& t = TableNodes[idx];

	if (col < 0 || col >= t.Cols) return;

	// 只剩最后一列时，删除该列意味着「整张表格彻底消失」：
	// 先把表格覆盖区域内的笔迹全部连带删除，再关闭表格。
	// 这正是需求「即使只剩一个单元格也要显示 -，点击后完全删除」的落点。
	if (t.Cols <= 1)
	{
		vector<pair<int, int>> lastHits;
		TableCollectHitsInRect(t.X, t.Y, TableRight(t), TableBottom(t), lastHits);
		TableDeleteStrokes(lastHits);

		TableEraseNode(idx);
		FlushWriteLayer = true;
		return;
	}

	int l = TableColLeft(t, col);
	int r = l + TableColSize(t, col);

	// ① 先删除该列覆盖区域内的笔迹
	vector<pair<int, int>> hits;
	TableCollectHitsInRect(l, t.Y, r, TableBottom(t), hits);
	TableDeleteStrokes(hits);

	// ② 再让右侧内容左移，保持与表格网格对齐
	TableShiftStrokesLeftOfCol(t, col);

	// 删除列：同步从尺寸数组移除对应项，否则后续列会沿用被删除列的宽度
	TableEnsureSize(t);
	if (col < (int)t.ColWidths.size())
		t.ColWidths.erase(t.ColWidths.begin() + col);

	t.Cols -= 1;

	FlushWriteLayer = true;
}

//删除指定行（连带删除该行内笔迹，并把下方内容上移对齐）
static void TableRemoveRow(int idx, int row)
{
	if (idx < 0 || idx >= (int)TableNodes.size()) return;
	TableNode& t = TableNodes[idx];

	if (row < 0 || row >= t.Rows) return;

	// 只剩最后一行时，删除该行等同于整张表格消失（同 TableRemoveCol 的处理）
	if (t.Rows <= 1)
	{
		vector<pair<int, int>> lastHits;
		TableCollectHitsInRect(t.X, t.Y, TableRight(t), TableBottom(t), lastHits);
		TableDeleteStrokes(lastHits);

		TableEraseNode(idx);
		FlushWriteLayer = true;
		return;
	}

	int top = TableRowTop(t, row);
	int b = top + TableRowSize(t, row);

	// ① 删除该行覆盖区域内的笔迹
	vector<pair<int, int>> hits;
	TableCollectHitsInRect(t.X, top, TableRight(t), b, hits);
	TableDeleteStrokes(hits);

	// ② 再让下方内容上移，保持与表格网格对齐
	TableShiftStrokesAboveRow(t, row);

	// 删除行：同步从尺寸数组移除对应项，否则后续行会沿用被删除行的高度
	TableEnsureSize(t);
	if (row < (int)t.RowHeights.size())
		t.RowHeights.erase(t.RowHeights.begin() + row);

	t.Rows -= 1;

	FlushWriteLayer = true;
}

//新增一列：新列追加在最右侧，其覆盖区域为空白，无需搬移笔迹
static void TableAddCol(TableNode& t)
{
	TableEnsureSize(t);

	t.Cols += 1;
	t.ColWidths.push_back(TableColW());

	TableClampToView(t);
	FlushWriteLayer = true;
}

//新增一行：新行追加在最底部，其覆盖区域为空白，无需搬移笔迹
static void TableAddRow(TableNode& t)
{
	TableEnsureSize(t);

	t.Rows += 1;
	t.RowHeights.push_back(TableRowH());

	TableClampToView(t);
	FlushWriteLayer = true;
}

//「列末尾 +」按钮圆心（世界坐标）：位于第一行末尾、表格右侧外一点
static Vector2i TableAddColBtnPos(TableNode& t)
{
	int r = TableBtnR();
	return { TableRight(t) + r + TableBtnInset(), TableRowTop(t, 0) + TableRowSize(t, 0) / 2 };
}

//「行末尾 +」按钮圆心（世界坐标）：位于第一列末尾、表格下方外一点
static Vector2i TableAddRowBtnPos(TableNode& t)
{
	int r = TableBtnR();
	return { TableColLeft(t, 0) + TableColSize(t, 0) / 2, TableBottom(t) + r + TableBtnInset() };
}

//表头单元格右上角的「-」按钮圆心（世界坐标）。
// 说明：- 按钮画在单元格内部右上角，圆心相对右上角内缩 inset + r。
static Vector2i TableDelBtnPos(TableNode& t, int row, int col)
{
	int r = TableBtnR();
	int in = TableBtnInset();

	int cellR = TableColLeft(t, col) + TableColSize(t, col);
	int cellT = TableRowTop(t, row);

	return { cellR - in - r, cellT + in + r };
}

//从容器中摘除第 idx 张表格，并修正「当前操作表格」下标。
// 用于把某张表删到只剩 1 行/1 列时整表移除的情形。
static void TableEraseNode(int idx)
{
	if (idx < 0 || idx >= (int)TableNodes.size()) return;

	TableNodes.erase(TableNodes.begin() + idx);

	// 下标体系变化后同步修正：删掉的若是当前操作表，回退到相邻表；
	// 否则当前下标可能需要前移一位。
	if (TableActIdx == idx) TableActIdx = (int)TableNodes.size() - 1;
	else if (TableActIdx > idx) TableActIdx -= 1;

	// 没有任何表格时同步复位命中状态，避免残留的按钮屏蔽影响书写
	if (TableNodes.empty())
	{
		TableActIdx = -1;
		TableActived = false;
		TableBtnHit = false;
		TableWasBtnHit = false;
		TableBtnHold = false;
		TableAreaHold = false;
		TableLastTouch = false;
	}
	else
	{
		TableActived = true;
		if (TableActIdx < 0) TableActIdx = (int)TableNodes.size() - 1;
	}
}

void WriteTable::Add()
{
	// 同一页面允许多张表格共存：每次点击「表格」插件都新增一张独立表格，
	// 不再因为已存在表格而拒绝添加。
	TableNode t;

	// 初始尺寸：3 行 3 列（含表头行/列），用户用 + 按钮继续扩展
	t.Rows = 3;
	t.Cols = 3;

	// 新表格从默认等距网格开始，避免沿用别的表格被撑大后的尺寸
	t.RowHeights.assign(t.Rows, TableRowH());
	t.ColWidths.assign(t.Cols, TableColW());

	// 初始坐标：按当前视口可见区域的中心居中。
	// 屏幕坐标 -> 世界坐标：world = screen / scale - CameraPos（与思导图 Update 一致）。
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	if (scale <= 0.0001f) scale = 1.0f;

	int viewW = (int)(WindowSize.x / scale);
	int viewH = (int)(WindowSize.y / scale);

	// 表格外框尺寸（不含 + 按钮的外扩部分）。
	// 取尺寸数组的累加值而非「行列数 × 默认尺寸」，这样后续被撑大的尺寸也能正确居中。
	TableEnsureSize(t);
	int tableW = 0, tableH = 0;
	for (auto& w : t.ColWidths) tableW += w;
	for (auto& h : t.RowHeights) tableH += h;

	int centerX = viewW / 2 - pd.CameraPos.x;
	int centerY = viewH / 2 - pd.CameraPos.y;

	// 多表共存时做阶梯错位：按已存在表格数量把新表右下偏移一个按钮直径，
	// 让用户能直观看到「又加了一张表」，也便于分别点击各自的 + / - 按钮。
	int offset = (int)TableNodes.size() * (TableBtnR() * 2 + TableBtnInset());

	t.X = centerX - tableW / 2 + offset;
	t.Y = centerY - tableH / 2 + offset;

	TableClampToView(t);

	TableNodes.push_back(t);

	// 新添加的表格成为当前操作对象
	TableActIdx = (int)TableNodes.size() - 1;
	TableActived = true;

	// 命中状态复位：避免上一张表的按钮粘滞标记影响新表的首帧交互
	TableBtnHit = false;
	TableWasBtnHit = false;
	TableBtnHold = false;
	TableAreaHold = false;
	TableLastTouch = false;

	FlushWriteLayer = true;
}

void WriteTable::Clear()
{
	// 清屏语义：移除当前页「全部」表格，而不只是清空某一 张
	TableNodes.clear();
	TableActIdx = -1;

	TableActived = false;
	TableBtnHit = false;
	TableWasBtnHit = false;
	TableBtnHold = false;
	TableAreaHold = false;
	TableLastTouch = false;
}

bool WriteTable::IsActive()
{
	return TableActived && !TableNodes.empty();
}

Vector2i WriteTable::GetOrigin()
{
	// 返回当前操作表格的左上角；无表格时回落 (0,0)
	TableNode* t = CurTable();
	if (!t) return { 0, 0 };
	return { t->X, t->Y };
}

bool WriteTable::IsBtnHit()
{
	return TableBtnHit;
}

/// <summary>
/// 按当前书写笔迹自动撑高行 / 撑宽列（表格的动态拓展）。
/// 与思维导图「内容越界即延展」的思路一致：只统计本次落笔的临时笔迹副本，
/// 当其纵向越过所在行的下边界、或横向越过所在列的右边界时，
/// 把该行高度 / 该列宽度增到刚好容纳，使同行（同列）内容与网格线一起避让。
/// 只增不减：避免抬笔或擦除后网格突然回缩产生跳动。
/// </summary>
/// <param name="t">参与动态撑开的目标表格。</param>
static void TableAutoExpand(TableNode& t)
{
	if (WriteDataTemp.empty()) return;

	// 按钮操作期间产生的残留笔迹不应撑大表格（与思维导图 CanAddLineLengh 同语义）
	if (TableBtnHold || TableWasBtnHit || TableAreaHold) return;

	TableEnsureSize(t);

	// 落笔点与格线之间的「预撑余量」：笔尖距离格线少于该值时即开始撑开，
	// 从而表现为「快要碰到边缘时就撑开」，而不是等笔迹压到格线上才突然弹开。
	// 取 4 倍笔宽作为下限（较原 2 倍放大一倍），使临界更早到来、撑开更从容。
	int padX = max(24, Tool::PenSize * 8);
	int padY = max(24, Tool::PenSize * 8);

	// 用「被撑大前的尺寸快照」做归属判定，避免前面撑大后又影响后续笔迹的归属
	vector<int> oldRowH = t.RowHeights;
	vector<int> oldColW = t.ColWidths;

	// 各行 / 各列的边界（世界坐标），由快照累加得到
	vector<int> rowTop(t.Rows + 1), colLeft(t.Cols + 1);
	rowTop[0] = t.Y;
	for (int i = 0; i < t.Rows; i++) rowTop[i + 1] = rowTop[i] + oldRowH[i];
	colLeft[0] = t.X;
	for (int i = 0; i < t.Cols; i++) colLeft[i + 1] = colLeft[i] + oldColW[i];

	int tableR = colLeft[t.Cols];
	int tableB = rowTop[t.Rows];

	// 每个行 / 列各自的追加量：只累计「本位行 / 本位列」自身的需求。
	// 旧实现把单个最大值套用到所有行列，结果整张表格被整体撑大，
	// 与需求「上下拓展只改那一行、左右拓展只改那一列」相违，已废弃。
	vector<int> addH(t.Rows, 0);
	vector<int> addW(t.Cols, 0);

	for (auto& d : WriteDataTemp)
	{
		// 取笔迹的四个端点包围盒（含柳叶笔起点），与撤销/擦除的判定口径保持一致
		float minX = min(d.x, d.x2);
		float maxX = max(d.x, d.x2);
		float minY = min(d.y, d.y2);
		float maxY = max(d.y, d.y2);
		if (!(d.StartX < 0 && d.StartY < 0))
		{
			minX = min(minX, (float)d.StartX);
			maxX = max(maxX, (float)d.StartX);
			minY = min(minY, (float)d.StartY);
			maxY = max(maxY, (float)d.StartY);
		}

		// 笔迹横向 / 纵向中心用于定位所属的列与行
		int cx = (int)((minX + maxX) * 0.5f);
		int cy = (int)((minY + maxY) * 0.5f);

		// 完全落在表格之外（例如在画布别处书写）则不参与撑开。
		// 容差取预撑余量的两倍，使「贴着表格外侧书写」也能带动边缘的行列生长。
		if (cx < t.X || cx > tableR + padX * 2 || cy < t.Y || cy > tableB + padY * 2) continue;

		// 定位所属行：找到包含中心的最后一行（越界视作最后一行继续向下延展）
		int row = t.Rows - 1;
		for (int i = 0; i < t.Rows; i++)
		{
			if (cy < rowTop[i + 1]) { row = i; break; }
		}

		// 定位所属列
		int col = t.Cols - 1;
		for (int i = 0; i < t.Cols; i++)
		{
			if (cx < colLeft[i + 1]) { col = i; break; }
		}

		// 纵向预撑：笔迹底边离该行下边界不足 padY 时就提前撑开本行。
		// 注意只与「本行」比较，因此上下拓展只会改变当前行的高度。
		int needH = (int)maxY + padY - rowTop[row + 1];
		if (needH > addH[row]) addH[row] = needH;

		// 横向预撑：笔迹右边离该列右边界不足 padX 时提前撑开本列。
		// 同样只与「本列」比较，因此左右拓展只会改变当前列的宽度。
		int needW = (int)maxX + padX - colLeft[col + 1];
		if (needW > addW[col]) addW[col] = needW;
	}

	// 是否存在需要生长的行 / 列
	bool growRow = false, growCol = false;
	for (int i = 0; i < t.Rows; i++) if (addH[i] > 0) { growRow = true; break; }
	for (int i = 0; i < t.Cols; i++) if (addW[i] > 0) { growCol = true; break; }
	if (!growRow && !growCol) return;

	// ① 行高生长：从最下面的行往上处理。
	// 这样某行撑大后，其下方笔迹先被搬走，上方行再搬移时不会重复搬动它们。
	for (int i = t.Rows - 1; i >= 0; i--)
	{
		if (addH[i] <= 0) continue;

		// 该行「撑开前」的下边界：中心点纵坐标大于等于此值的笔迹属于该行下方，
		// 需要跟随行高增长一起向下平移，否则会与网格错位。
		int boundary = rowTop[i + 1];
		t.RowHeights[i] += addH[i];
		TableShiftStrokesBelowY(boundary, addH[i]);
	}

	// ② 列宽生长：从最右边的列往左处理，理由同上（避免重复搬移）。
	for (int i = t.Cols - 1; i >= 0; i--)
	{
		if (addW[i] <= 0) continue;

		int boundary = colLeft[i + 1];
		t.ColWidths[i] += addW[i];
		TableShiftStrokesRightOfX(boundary, addW[i]);
	}

	// ③ 尺寸变大后表格可能下 / 右溢出视口，整表夹回可见范围。
	// TableClampToView 只平移表格左上角而不动笔迹，
	// 因此这里按位移量把整页笔迹一起搬，保证「表移动、内容跟着移动」。
	int oldX = t.X;
	int oldY = t.Y;
	TableClampToView(t);
	int dx = t.X - oldX;
	int dy = t.Y - oldY;
	if (dx != 0 || dy != 0)
		TableShiftAllStrokes(dx, dy);

	FlushWriteLayer = true;
}

//把「中心点纵坐标 >= 指定线」的已落笔笔迹整体下移 dy。
// 用于行高生长后，让该行下方的单元格内容跟随网格下移，保持对齐。
// 只处理已落笔数据（页面 Data），本次临时笔迹已画在正确位置，无需搬移。
static void TableShiftStrokesBelowY(int boundaryY, int dy)
{
	if (dy == 0) return;

	auto& page = GetCurPage();

	for (int a = 0; a < (int)page.Data.size(); a++)
	{
		for (int k = 0; k < (int)page.Data[a].size(); k++)
		{
			auto& d = page.Data[a][k];

			// 与 TableShiftStrokesAboveRow 使用同一套中心点口径（含柳叶笔起点）
			float cy = (d.y + d.y2) * 0.5f;
			if (!(d.StartX < 0 && d.StartY < 0)) cy = (cy + d.StartY) * 0.5f;

			if ((int)cy >= boundaryY)
				TableShiftStroke(d, 0, dy);
		}
	}
}

//把「中心点横坐标 >= 指定线」的已落笔笔迹整体右移 dx。
// 用于列宽生长后，让该列右侧的单元格内容跟随网格右移，保持对齐。
static void TableShiftStrokesRightOfX(int boundaryX, int dx)
{
	if (dx == 0) return;

	auto& page = GetCurPage();

	for (int a = 0; a < (int)page.Data.size(); a++)
	{
		for (int k = 0; k < (int)page.Data[a].size(); k++)
		{
			auto& d = page.Data[a][k];

			float cx = (d.x + d.x2) * 0.5f;
			if (!(d.StartX < 0 && d.StartY < 0)) cx = (cx + d.StartX) * 0.5f;

			if ((int)cx >= boundaryX)
				TableShiftStroke(d, dx, 0);
		}
	}
}

//把当前页「全部」已落笔笔迹整体平移 (dx, dy)。
// 用于表格被 TableClampToView 夹回视口时，让表与内容同步位移。
static void TableShiftAllStrokes(int dx, int dy)
{
	if (dx == 0 && dy == 0) return;

	auto& page = GetCurPage();

	for (int a = 0; a < (int)page.Data.size(); a++)
		for (int k = 0; k < (int)page.Data[a].size(); k++)
			TableShiftStroke(page.Data[a][k], dx, dy);
}

void WriteTable::Update()
{
	// 未激活：清空所有命中状态，不做任何交互判定
	if (!TableActived || TableNodes.empty())
	{
		TableBtnHit = false;
		TableWasBtnHit = false;
		TableBtnHold = false;
		TableAreaHold = false;
		TableLastTouch = false;
		return;
	}

	// 动态拓展：书写内容越界时自动撑高行 / 撑宽列（表格版的「思维导图延展」）。
	// 多表格共存时必须逐表判断：笔迹只会撑大它所属的那一张表，
	// 否则在两表之间书写会把两张表同时撑开。
	for (auto& tn : TableNodes) TableAutoExpand(tn);

	Vector2i screenPos = XMsg::TouchMsg::GetTouchPos();
	bool touching = IsTouching();

	// 识别"按下的一瞬间"，避免长按按钮连续增删
	bool pressed = touching && !TableLastTouch;
	TableLastTouch = touching;

	// 世界 -> 屏幕：与 Draw 使用完全相同的表达式与取整顺序，
	// 保证命中点与视觉点逐像素重合（缩放后不会系统性偏移）。
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	if (scale <= 0.0001f) return;

	float camX = pd.CameraPos.x * scale;
	float camY = pd.CameraPos.y * scale;
	auto SX = [&](int x) { return (int)(x * scale + camX); };
	auto SY = [&](int y) { return (int)(y * scale + camY); };

	// 命中半径：世界半径映射到屏幕后加少量固定容差（手指接触面积）
	int r = TableBtnR();
	int hitR = max(2, (int)(r * scale) + 2);
	int hitR2 = hitR * hitR;

	auto HitCircle = [&](Vector2i center) -> bool
		{
			int cx = SX(center.x);
			int cy = SY(center.y);
			int dx = screenPos.x - cx;
			int dy = screenPos.y - cy;
			return dx * dx + dy * dy <= hitR2;
		};

	// 只在「按钮附近」屏蔽：需求是「在表格里可以正常写字，只有按钮区域不能穿透」，
	// 所以这里不能再把整张表格外框都算作命中——那样表格内部就完全写不进字了。
	// 仅对按钮圆做圆形命中又太窄：手指实际接触面积大于视觉圆，按下点略微偏出
	// 按钮边缘就会漏屏蔽，从而穿透到画布留下短笔画。
	// 折中方案：以每个按钮圆心为中心，取 hitR 的若干倍作为方形安全区，
	// 既覆盖手指的接触误差，又不会侵占单元格的书写空间。
	int safeHalf = hitR * 2;   // 安全区半边长（屏幕像素），约等于按钮直径
	auto HitSafe = [&](Vector2i center) -> bool
		{
			int cx = SX(center.x);
			int cy = SY(center.y);
			return (abs(screenPos.x - cx) <= safeHalf && abs(screenPos.y - cy) <= safeHalf);
		};

	// ---------- 逐表命中检测 ----------
	// 多表格共存后，一次触控可能落在任意一张表上，因此需要遍历全部表格：
	//   hitIdx  = 命中的表格下标（-1 表示没有命中任何按钮）
	//   其余变量记录该表上具体命中的是哪个 + / - 按钮
	int hitIdx = -1;
	bool hoverAddCol = false;
	bool hoverAddRow = false;
	int hoverDelRow = -1;   // 待删除的行号（由第一列的 - 触发）
	int hoverDelCol = -1;   // 待删除的列号（由第一行的 - 触发）
	bool inBtnArea = false; // 触控点是否落在任一表格的按钮安全区内

	for (int ti = 0; ti < (int)TableNodes.size(); ti++)
	{
		TableNode& t = TableNodes[ti];

		bool addCol = HitCircle(TableAddColBtnPos(t));
		bool addRow = HitCircle(TableAddRowBtnPos(t));

		// - 按钮只出现在第一行与第一列的表头单元格内：
		//   第一列的表头格 -> 删除该行；第一行的表头格 -> 删除该列。
		int delRow = -1;
		int delCol = -1;

		// 只剩 1 行 1 列时，左上角格同时命中「删列」与「删行」两套判定：
		// 此时不论走哪条分支，结果都是「清空整表」，但为避免同时置位两个标志导致
		// 判定顺序依赖，这里显式只按「删列」处理（TableRemoveCol 内含清表分支）。
		if (t.Rows <= 1 && t.Cols <= 1)
		{
			if (HitCircle(TableDelBtnPos(t, 0, 0))) delCol = 0;
		}
		else
		{
			for (int c = 0; c < t.Cols; c++)
			{
				if (HitCircle(TableDelBtnPos(t, 0, c))) { delCol = c; break; }
			}
			for (int rr = 0; rr < t.Rows; rr++)
			{
				if (HitCircle(TableDelBtnPos(t, rr, 0))) { delRow = rr; break; }
			}
		}

		bool curHit = addCol || addRow || delRow >= 0 || delCol >= 0;

		// 安全区判定：把所有 + / - 按钮都纳入，防止手指接触误差导致穿透书写
		bool area = curHit;

		if (!area && (HitSafe(TableAddColBtnPos(t)) || HitSafe(TableAddRowBtnPos(t))))
			area = true;

		if (!area)
		{
			if (t.Rows <= 1 && t.Cols <= 1)
			{
				// 只剩 1 行 1 列时，左上角格的 - 同时代表「删行」与「删列」
				if (HitSafe(TableDelBtnPos(t, 0, 0))) area = true;
			}
			else
			{
				for (int c = 0; c < t.Cols && !area; c++)
				{
					if (HitSafe(TableDelBtnPos(t, 0, c))) area = true;
				}
				for (int rr = 0; rr < t.Rows && !area; rr++)
				{
					if (HitSafe(TableDelBtnPos(t, rr, 0))) area = true;
				}
			}
		}

		// 安全区只需知道「是否落在某张表的按钮区」，可直接累积
		if (area) inBtnArea = true;

		// 精确命中只记录第一张命中的表，避免同一点位命中多表时操作对象不确定
		if (hitIdx < 0 && curHit)
		{
			hitIdx = ti;
			hoverAddCol = addCol;
			hoverAddRow = addRow;
			hoverDelRow = delRow;
			hoverDelCol = delCol;
		}
	}

	// 命中任何一张表的按钮，都把该表设为当前操作对象
	if (hitIdx >= 0) TableActIdx = hitIdx;

	// 兼容旧逻辑命名：单元格内部不再整体屏蔽，只有按钮安全区才屏蔽
	bool inTableArea = inBtnArea;

	// 按钮命中优先，其次才是表格外框的整体屏蔽
	bool curHit = hitIdx >= 0;

	// 粘滞标记：一次触控周期内只要命中过按钮（或按下点落在按钮安全区内），
	// 就屏蔽书写直到抬手，防止按住按钮时坐标轻微漂移导致中途漏屏蔽、
	// 进而把触控穿透到画布留下多余笔迹。
	if (touching)
	{
		if (curHit || (pressed && inTableArea)) TableWasBtnHit = true;
		if (pressed) TableAreaHold = inTableArea;
	}
	else
	{
		TableWasBtnHit = false;
		TableAreaHold = false;
	}

	// 屏蔽范围 = 按钮命中 或 本次触控起始点落在按钮安全区内
	TableBtnHit = TableWasBtnHit || TableAreaHold;

	// 按钮按住期间抑制其他依赖本帧笔迹的逻辑（与思导图同语义）
	if (pressed)
	{
		if (curHit) TableBtnHold = true;
	}
	else if (touching && curHit)
	{
		TableBtnHold = true;
	}
	if (!touching) TableBtnHold = false;

	if (!pressed) return;

	// ---------- 点击响应 ----------
	// 没有命中任何表格按钮时无事可做
	if (hitIdx < 0) return;

	// 删除优先于新增：- 按钮位于单元格内部，某些布局下可能与 + 的命中圈靠近，
	// 优先处理删除可以避免误加行列。
	if (hoverDelCol >= 0)
	{
		TableRemoveCol(hitIdx, hoverDelCol);
		return;
	}

	if (hoverDelRow >= 0)
	{
		TableRemoveRow(hitIdx, hoverDelRow);
		return;
	}

	if (hoverAddCol)
	{
		TableAddCol(TableNodes[hitIdx]);
		return;
	}

	if (hoverAddRow)
	{
		TableAddRow(TableNodes[hitIdx]);
		return;
	}
}

void WriteTable::Draw(RenderTarget& dest)
{
	// 未激活或当前页没有表格时无需绘制
	if (!TableActived || TableNodes.empty()) return;

	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	float camX = pd.CameraPos.x * scale;
	float camY = pd.CameraPos.y * scale;

	// 世界坐标 -> 屏幕坐标（与 Update 中的 SX/SY 完全一致）
	auto SX = [&](int x) { return (int)(x * scale + camX); };
	auto SY = [&](int y) { return (int)(y * scale + camY); };

	int r = TableBtnR();
	int in = TableBtnInset();

	// 网格线宽：与思导图底线同量级，保证视觉统一
	int lw = max(2, WindowSize.y / 260);

	// 按钮：+ 加列（第一行末尾外侧）、+ 加行（第一列末尾外侧）
	int arm = max(2, (int)(r * 0.5f));
	int aw = max(2, lw);
	int shownR = max(2, (int)(r * scale));

	// 逐张表格绘制：多表格共存时每张表各自绘制网格与按钮
	for (auto& t : TableNodes)
	{
		int right = TableRight(t);
		int bottom = TableBottom(t);

		// 网格线：先画全部横线，再画全部竖线。
		// 使用浅灰色，保证在白色纸面上既可见又不抢手写内容的视觉重心。
		XGraph::SetColor(Color(180, 180, 180));
		XGraph::LineShape::SetLineWidth(lw);

		// 逐行累加前缀坐标绘制横线：行高可被书写内容动态撑大，不能再按固定高度等距绘制
		int lineY = t.Y;
		for (int row = 0; row <= t.Rows; row++)
		{
			int y = SY(lineY);
			XGraph::LineShape::Line((float)SX(t.X), (float)y, (float)SX(right), (float)y, dest);
			lineY += TableRowSize(t, row);
		}

		// 同理逐列累加前缀坐标绘制竖线
		int lineX = t.X;
		for (int col = 0; col <= t.Cols; col++)
		{
			int x = SX(lineX);
			XGraph::LineShape::Line((float)x, (float)SY(t.Y), (float)x, (float)SY(bottom), dest);
			lineX += TableColSize(t, col);
		}

		// + 加列按钮
		{
			Vector2i c = TableAddColBtnPos(t);
			int bx = SX(c.x);
			int by = SY(c.y);

			XGraph::SetFillColor(Color(240, 240, 240));
			XGraph::CircleShape::FillCircle_WithoutBorder(bx, by, shownR, dest);

			XGraph::SetColor(Color(30, 30, 30));
			XGraph::LineShape::SetLineWidth(aw);
			XGraph::LineShape::Line(bx - arm, by, bx + arm, by, dest);
			XGraph::LineShape::Line(bx, by - arm, bx, by + arm, dest);
		}

		// + 加行按钮
		{
			Vector2i c = TableAddRowBtnPos(t);
			int bx = SX(c.x);
			int by = SY(c.y);

			XGraph::SetFillColor(Color(240, 240, 240));
			XGraph::CircleShape::FillCircle_WithoutBorder(bx, by, shownR, dest);

			XGraph::SetColor(Color(30, 30, 30));
			XGraph::LineShape::SetLineWidth(aw);
			XGraph::LineShape::Line(bx - arm, by, bx + arm, by, dest);
			XGraph::LineShape::Line(bx, by - arm, bx, by + arm, dest);
		}

		// 表头单元格右上角内部的 - 按钮：
		// 第一行的每个格子 -> 删除该列；第一列的每个格子 -> 删除该行。
		// 关键约束：**左上角单元格（row=0, col=0）必须无条件绘制 -**。
		// 之前用「第一行 c==0 跳过 + 第一列 rr 从 1 开始」两段循环，
		// 1x1 时两段都跳过左上角，表格就再也删不掉了；
		// 现在改为：左上角单独无条件绘制一次，其余格子按表头分别在各自循环里绘制，
		// 既保证任何行数/列数下左上角都有 -，也避免同一坐标重复画两个按钮。
		//
		// 统一的 - 按钮绘制辅助：红底 + 白色横杠，视觉风格与 + 按钮保持一致
		auto DrawDelBtn = [&](int row, int col)
			{
				Vector2i p = TableDelBtnPos(t, row, col);
				int bx = SX(p.x);
				int by = SY(p.y);

				XGraph::SetFillColor(Color(255, 100, 100));
				XGraph::CircleShape::FillCircle_WithoutBorder(bx, by, shownR, dest);

				XGraph::SetColor(Color(255, 255, 255));
				XGraph::LineShape::SetLineWidth(aw);
				XGraph::LineShape::Line(bx - arm, by, bx + arm, by, dest);
			};

		// ① 左上角单元格：始终绘制 -（不论行列数是多少，包括 1x1）
		DrawDelBtn(0, 0);

		// ② 第一行的其余格子（c >= 1）：删除对应列
		for (int c = 1; c < t.Cols; c++)
		{
			DrawDelBtn(0, c);
		}

		// ③ 第一列的其余格子（rr >= 1）：删除对应行
		for (int rr = 1; rr < t.Rows; rr++)
		{
			DrawDelBtn(rr, 0);
		}
	}
}

#pragma endregion

#pragma endregion

//柳叶笔
#pragma region MyRegion

void DrawFilledPolygon(
	const vector<Vector2i>& points,
	const Color& color,
	RenderTarget& target)
{
	if (points.size() < 3) return;

	// 把 Vector2i 转成 Vector2f 给 ConvexShape 用
	sf::ConvexShape polygon;
	polygon.setPointCount(points.size());
	for (size_t i = 0; i < points.size(); ++i)
	{
		polygon.setPoint(i, sf::Vector2f(
			static_cast<float>(points[i].x),
			static_cast<float>(points[i].y)
		));
	}

	polygon.setFillColor(color);
	polygon.setOutlineThickness(0); // 无边框

	target.draw(polygon);
}

#pragma endregion

//擦除
#pragma region MyRegion

//草稿层
bool TempLayer = false;

static void InvalidateEraseHitBox();

//放大橡皮擦
void ExEraseSize(bool Ex)
{
	static int size = 0;

	if(Ex)
	{
		if(Write::EraseSize != EraseBasicSize * 2)
		{
			size = Write::EraseSize;
			Write::EraseSize = EraseBasicSize * 2;
			// 尺寸改变后必须立刻丢弃命中框缓存，否则下一帧仍按旧尺寸判定，
			// 表现为「刚放大橡皮擦时擦不到外圈」，手感发滞。
			InvalidateEraseHitBox();
		}
	}
	else 
	{
		if (Write::EraseSize != size)
		{
			if (size > 0)
			{
				Write::EraseSize = size;
				InvalidateEraseHitBox();
			}
		}
	}
}

bool IsErase()
{
	// 多指 ，始终擦除
	if (TouchNum > 5)
	{
		ExEraseSize(true);
		return true;
	}

	// 单指/鼠标 ， 需要工具是橡皮
	if (Tool::ToolCount == 1 && (TouchNum == 1 || XMsg::KeyMsg::Keystate(VK::MouseLeft)) && TouchNum < 2)
	{
		ExEraseSize(false);

		return true;
	}

	return false;
}

//是否需要推入撤销栈
bool NeedPushUnDoStack = true;

// 本次擦除动作（一次按下到抬起）的累积快照：行下标 -> 该行「擦除前」内容。
// 之所以放在全局而非 DrawLayer 内部：一次拖动擦除会跨越多帧调用 DrawLayer，
// 需要跨帧累积；同时擦除动作可能在「抬手帧」结束，而 DrawLayer 早于该判定运行，
// 因此本容器由擦除逻辑写入、由 WriteT 在抬起时统一封口入栈。
static vector<pair<int, vector<WriteData>>> g_EraseBatch;

// 把当前累积的擦除快照封口为「一步」推入撤销栈。
// 仅当确有内容被擦除时才入栈，避免产生无效撤销步；调用后清空累积容器。
static void FlushEraseBatch(PageDataS& page)
{
	if (g_EraseBatch.empty()) return;

	UnDoStack node;
	node.Index = -1;											// 批量擦除不使用单行索引
	node.UnDoData.clear();										// 置空：非单行修改分支
	node.PageSnapshot.clear();									// 置空：非整页清空分支
	node.EraseSnapshot = move(g_EraseBatch);				// 本次擦除前的整行快照集合

	page.UnDoData.push(move(node));
	g_EraseBatch.clear();

	// 撤销一次就必须成为「一步」：这里立刻清空累积容器，保证下次擦除另起一步。
	// 之前只在别处清理，导致快照被后续擦除覆盖或一直不入栈，表现为「擦除后撤销不管用」。
}

// 记录一行的「擦除前」快照到当前擦除批次。
// 同一行在一次擦除动作中可能被连续擦掉多条笔画，只保留「该行首次被擦除前」的完整内容：
// 若重复覆盖为更晚的快照，撤销时会把中间态当成初态，丢失最先被擦掉的那部分笔画。
static void RecordEraseSnapshot(const int rowIndex, const vector<WriteData>& before)
{
	for (auto& item : g_EraseBatch)
	{
		if (item.first == rowIndex) return;
	}
	g_EraseBatch.push_back({ rowIndex, before });
}

 // 线段与矩形相交（含端点在内）
static bool LineHitRect(int x1, int y1, int x2, int y2, int rx, int ry, int rw, int rh)
{
	// 端点之一在矩形内
	if ((x1 >= rx && x1 <= rx + rw && y1 >= ry && y1 <= ry + rh) ||
		(x2 >= rx && x2 <= rx + rw && y2 >= ry && y2 <= ry + rh))
		return true;

	// 跨立实验：线段与矩形四边逐一检测
	int e[4][4] = {
		{rx, ry, rx + rw, ry},          // 上
		{rx, ry + rh, rx + rw, ry + rh}, // 下
		{rx, ry, rx, ry + rh},           // 左
		{rx + rw, ry, rx + rw, ry + rh}  // 右
	};

	for (int i = 0; i < 4; i++)
	{
		int ax = x2 - x1, ay = y2 - y1;
		int bx = e[i][2] - e[i][0], by = e[i][3] - e[i][1];
		int dx = e[i][0] - x1, dy = e[i][1] - y1;

		int d = ax * by - ay * bx;
		if (d == 0) continue; // 平行

		float t = (float)(dx * by - dy * bx) / d;
		float u = (float)(dx * ay - dy * ax) / d;

		if (t >= 0 && t <= 1 && u >= 0 && u <= 1)
			return true;
	}
	return false;
}

static int EraseStf = WindowSize.x;

// ---------------------------------------------------------------------------
// 橡皮擦命中判定的「帧内缓存」
// ---------------------------------------------------------------------------
// 一次拖动擦除会在同一帧内调用 NeedErase 上千次（每个可见线段一次），
// 而橡皮擦矩形在一帧内是固定的。旧实现每次调用都重新算一遍
// 「笔宽 / ScreenScale * EraseStf」并反复构造 8 个边界值，属于纯重复计算。
// 这里把矩形按帧缓存起来：只要尺寸或位置没变就直接复用，避免重复算术。
struct EraseHitBox
{
	bool valid = false;   ///< 缓存是否有效
	int size = -1;        ///< 生成缓存时的橡皮擦尺寸（Write::EraseSize）
	int scale = -1;       ///< 生成缓存时的屏幕缩放（ScreenScale）
	int posX = 0;         ///< 生成缓存时的橡皮擦中心 X（窗口坐标）
	int posY = 0;         ///< 生成缓存时的橡皮擦中心 Y（窗口坐标）

	int left = 0;         ///< 命中框左边界（含）
	int top = 0;          ///< 命中框上边界（含）
	int right = 0;        ///< 命中框右边界（含）
	int bottom = 0;       ///< 命中框下边界（含）
	int w = 0;            ///< 命中框宽度（供 LineHitRect 使用）
	int h = 0;            ///< 命中框高度（供 LineHitRect 使用）
};

static EraseHitBox g_EraseHit;

/// <summary>
/// 取当前帧的橡皮擦命中框；尺寸或位置变化时自动重建，否则直接复用。
/// </summary>
/// <param name="ErasePos">橡皮擦中心点（窗口坐标）。</param>
/// <returns>命中框的常量引用。</returns>
static const EraseHitBox& GetEraseHitBox(const Vector2i& ErasePos)
{
	const int size = Write::EraseSize;
	if (g_EraseHit.valid &&
		g_EraseHit.size == size &&
		g_EraseHit.scale == ScreenScale &&
		g_EraseHit.posX == ErasePos.x &&
		g_EraseHit.posY == ErasePos.y)
	{
		return g_EraseHit;
	}

	// 尺寸换算保持与原实现完全一致，避免改变既有命中手感
	const int rw = size * 2 / ScreenScale * EraseStf;
	const int rh = size * 2.8 / ScreenScale * EraseStf;

	g_EraseHit.valid = true;
	g_EraseHit.size = size;
	g_EraseHit.scale = ScreenScale;
	g_EraseHit.posX = ErasePos.x;
	g_EraseHit.posY = ErasePos.y;
	g_EraseHit.w = rw;
	g_EraseHit.h = rh;
	g_EraseHit.left = ErasePos.x - rw / 2;
	g_EraseHit.top = ErasePos.y - rh / 2;
	g_EraseHit.right = g_EraseHit.left + rw;
	g_EraseHit.bottom = g_EraseHit.top + rh;

	return g_EraseHit;
}

/// <summary>
/// 强制失效命中框缓存：橡皮擦尺寸/缩放被外部改动后（如放大橡皮擦）立即重建，
/// 避免复用上一步的旧矩形导致命中区域滞后一帧。
/// </summary>
static void InvalidateEraseHitBox()
{
	g_EraseHit.valid = false;
}

// 点是否落在命中框内（内联，避免每次调用走函数开销）
static inline bool EraseHitPoint(const EraseHitBox& box, float x, float y)
{
	return x > box.left && y > box.top && x < box.right && y < box.bottom;
}

bool NeedErase(const int& sx1, const int& sy1, const int& sx2, const int& sy2, Vector2i& ErasePos, bool IsLeaf = false, const int& ssx1 = -1, const int& ssy1 = -1)
{
	if (!IsErasing || Tool::IsInBar) return false;

	const EraseHitBox& box = GetEraseHitBox(ErasePos);

	// 走「端点内插」的最快路径：两端点任一落在框内即命中，
	// 这是绝大多数笔迹的情况，避免进入开销更大的线段-矩形相交测试。
	if (EraseHitPoint(box, (float)sx1, (float)sy1)) return true;
	if (EraseHitPoint(box, (float)sx2, (float)sy2)) return true;

	// 非柳叶笔只判端点，命中不到就结束
	if (!IsLeaf) return false;

	// 柳叶笔带起点：再判两条「起点->端点」的边是否穿过橡皮擦矩形
	if (ssx1 > -1 && ssy1 > -1)
	{
		if (LineHitRect(ssx1, ssy1, sx1, sy1, box.left, box.top, box.w, box.h)) return true;
		if (LineHitRect(ssx1, ssy1, sx2, sy2, box.left, box.top, box.w, box.h)) return true;
	}

	return false;
}

//绘制橡皮擦
void DrawEraseRect(RenWin& window)
{
	if (!IsErasing || Tool::IsInBar) return;
	
	Vector2i erasePos = XMsg::MouseMsg::GetMousePosWindow();

	static float BasicScale = WindowSize.x / 950.0 * ScreenScale / 512.0;
	float ImgScale = BasicScale * Write::EraseSize;

	static IMAGE Erase;
	static bool init = false;
	if (!init)
	{
		init = true;

		XImage::NewImage(Erase, ImgPath + L"Erase\\Erase.dll");
		XImage::SetImageSmooth(Erase, false);
	}

	XImage::PutScaleImage(Erase, erasePos.x, erasePos.y, ImgScale, ImgScale,window, 0.5, 0.5);

	WriteStopTime = 10;
}

#pragma endregion

//绘制
#pragma region MyRegion

int Write::DrawLayerCount = 0;

static void SDFBatchPushCurve(sf::RenderTarget& target,
	const vector<Vector2f>& pts,
	Vector2f from, Vector2f to,
	float scale, const Vector2i& camPos)
{
	if (pts.size() < 2)
	{
		SDFBatchPush(target, from.x, from.y, to.x, to.y);
		return;
	}

	for (size_t i = 0; i + 1 < pts.size(); ++i)
	{
		SDFBatchPush(target,
			(pts[i].x + camPos.x) * scale, (pts[i].y + camPos.y) * scale,
			(pts[i + 1].x + camPos.x) * scale, (pts[i + 1].y + camPos.y) * scale);
	}
}

//绘制书写层
void DrawLayer(RenderTarget& window)
{
	auto& pd = GetCurPage();

	// 仅当"内容变化"（新笔画入栈/撤销/擦除/换页）时才全量重绘历史层；
	// 相机平移/缩放时历史笔画只是整体位移，直接复用已有纹理并整体平移贴图，
	// 避免每帧对全部历史笔画重新跑一遍 CPU 遍历 + GPU 光栅（移动卡顿的主因）。
	static Vector2i CamPosTemp;
	static int ScaleTemp = -1;
	const bool contentDirty = FlushWriteLayer || IsErasing;

	Vector2i ErasePos = XMsg::MouseMsg::GetMousePosWindow();

	if (contentDirty)
	{
		Write::DrawLayerCount = 0;

		WriteLayer.clear(Color::Transparent);
		LightLayer.clear(Color(255,255,255,0));

		bool IsLight = false;

		// SDF 渲染器可用时优先使用距离场绘制（解析 AA、每像素只算一次距离）；
		// 不可用时回退到原有的 XBatch 批量提交路径。
		bool useSDF = SDFLineRenderer::Instance().Ready();

		// 当前 SDF 批次的目标层（普通层或荧光层）
		bool BatchOnLight = false;
		bool BatchOpened = false;

		if (useSDF)
		{
			// 延迟到遇到第一条线段时才 Begin，避免空批次
		}
		else XBatch::begin(WriteLayer);

		float scale = pd.Scale / 100.0f;  // 缩放因子（100 = 原尺寸）

		float camScaleX = pd.CameraPos.x * scale;
		float camScaleY = pd.CameraPos.y * scale;

		// 擦除阶段的「橡皮擦包围盒」：只有与它相交的笔迹才需要做精确命中判定。
		// 之前每条可见笔迹都要走一次 NeedErase（含 float 转换与多次比较），
		// 而一帧内绝大多数笔迹离橡皮擦很远，全量精确判定是擦除卡顿的主因。
		// 这里用整数包围盒先做一次粗筛，把精确判定的调用量降到“橡皮擦附近”的量级。
		int hitLeft = 0, hitTop = 0, hitRight = 0, hitBottom = 0;
		// 需要清空的行（本帧命中过擦除）：用于末尾统一压缩，避免命中时反复搬移整行
		vector<int> eraseRows;
		if (IsErasing && !Tool::IsInBar)
		{
			// 用一段足够远的哑位置不会命中；这里直接取当前鼠标位置构造命中框
			const EraseHitBox& hb = GetEraseHitBox(ErasePos);
			hitLeft = hb.left;
			hitTop = hb.top;
			hitRight = hb.right;
			hitBottom = hb.bottom;
		}
		else
		{
			// 非擦除态：把包围盒设为「永不命中」，后续粗筛会直接跳过所有精确判定
			hitLeft = hitTop = 1;
			hitRight = hitBottom = 0;
		}

		int Size = pd.Data.size();
		for (int i = 0; i < Size; ++i)
		{
			//抽样
			static const int CHECKRECTBLOCK = 300;
			bool NeedDraw = false;

			//缓存 size()，避免循环中反复调用
			int dataSize = (int)pd.Data[i].size();
			int block = min(CHECKRECTBLOCK, dataSize / 2);
			if (block > 0)
			{
				for (int c = 0; c < dataSize; c += block)
				{
					auto& data = pd.Data[i][c];

					float sx1 = data.x * scale + camScaleX;
					float sy1 = data.y * scale + camScaleY;
					float sx2 = data.x2 * scale + camScaleX;
					float sy2 = data.y2 * scale + camScaleY;
					float ssx1 = data.StartX * scale + camScaleX;
					float ssy1 = data.StartY * scale + camScaleY;

					if (sx1 < 0 && sx2 < 0) continue;
					if (sy1 < 0 && sy2 < 0) continue;
					if (sy1 > WindowSize.y && sy2 > WindowSize.y) continue;
					if (sx1 > WindowSize.x && sx2 > WindowSize.x) continue;

					NeedDraw = true;
					break;
				}
			}

			if(NeedDraw)
			{
				Write::DrawLayerCount += 1;

				for (int k = 0; k < pd.Data[i].size(); ++k)
				{
					auto& data = pd.Data[i][k];

					float sx1 = data.x * scale + camScaleX;
					float sy1 = data.y * scale + camScaleY;
					float sx2 = data.x2 * scale + camScaleX;
					float sy2 = data.y2 * scale + camScaleY;
					float ssx1 = data.StartX * scale + camScaleX;
					float ssy1 = data.StartY * scale + camScaleY;

					if (sx1 < 0 && sx2 < 0) continue;
					if (sy1 < 0 && sy2 < 0) continue;
					if (sy1 > WindowSize.y && sy2 > WindowSize.y) continue;
					if (sx1 > WindowSize.x && sx2 > WindowSize.x) continue;

					if (Debug)
					{
						if (k % CHECKRECTBLOCK == 0)
						{
							XGraph::SetColor(Color::Yellow);
							static int size = WindowSize.x / 100;
							XGraph::SetFillColor(Color(255,0,0,100));
							XGraph::LineShape::SetLineWidth(5);
							XGraph::CircleShape::FillCircle(sx1, sy1, size, WriteLayer);
							XGraph::CircleShape::FillCircle(sx2, sy2, size, WriteLayer);
						}
					}

					//擦除逻辑
					if (!TempLayer || data.TempLayer)
					{
						if(NeedErase(sx1, sy1, sx2, sy2, ErasePos))
						{
							// 粗筛：笔迹包围盒与橡皮擦包围盒完全不相交时，无需进入精确判定。
							// 柳叶笔额外把起点纳入包围盒，避免大面积填充笔迹被误剔除。
							float minX = min(sx1, sx2);
							float maxX = max(sx1, sx2);
							float minY = min(sy1, sy2);
							float maxY = max(sy1, sy2);
							if (data.StartX >= 0 || data.StartY >= 0)
							{
								minX = min(minX, ssx1);
								maxX = max(maxX, ssx1);
								minY = min(minY, ssy1);
								maxY = max(maxY, ssy1);
							}

							const bool nearEraser =
								maxX >= (float)hitLeft && minX <= (float)hitRight &&
								maxY >= (float)hitTop && minY <= (float)hitBottom;

							if (nearEraser)
							{
								if (data.StartX < 0 && data.StartY < 0)
								{
									// 本行首次被擦除时记下「擦除前」整行快照，累积到本次擦除批次；
										// 抬笔后由 WriteT 调 FlushEraseBatch 整体入栈一步，实现「一次擦除=一步撤销」。
										// 入栈时机必须在真正修改数据之前，且此时 pd.Data[i] 仍为「擦除前」内容。
									if (!pd.Data[i].empty())
										RecordEraseSnapshot(i, pd.Data[i]);

									// 标记该行已命中过擦除（同一行只压一次，末尾统一压缩）
									if (eraseRows.empty() || eraseRows.back() != i)
										eraseRows.push_back(i);

									// 先与末尾交换再弹出：O(1) 删除，避免 erase 的整段搬移。
									// 交换后当前位置变成原末尾元素，需要重新判定它，故 k 不自增。
									swap(pd.Data[i][k], pd.Data[i].back());
									pd.Data[i].pop_back();
									--k;
									continue;
								}
								else
								{
									if (NeedErase(sx1, sy1, sx2, sy2, ErasePos, true, ssx1, ssy1))
									{
										// 同上：柳叶笔（带起点）命中时也累积到批量快照，抬笔后整体作为一步入栈
										if (!pd.Data[i].empty())
											RecordEraseSnapshot(i, pd.Data[i]);

										if (eraseRows.empty() || eraseRows.back() != i)
											eraseRows.push_back(i);

										swap(pd.Data[i][k], pd.Data[i].back());
										pd.Data[i].pop_back();
										--k;
										continue;
									}
								}
							}
						}
					}

					bool shouldBeLight = data.Light;

					if (shouldBeLight != IsLight)
					{
						if (useSDF)
						{
							// SDF 批次必须切换目标层前冲刷，因为一次 draw 只能作用于一个目标
							if (BatchOpened && BatchOnLight != shouldBeLight)
							{
								SDFBatchFlush(BatchOnLight ? LightLayer : WriteLayer);
								BatchOpened = false;
							}
						}
						else
						{
							XBatch::end();
							if (shouldBeLight)
								XBatch::begin(LightLayer);
							else
								XBatch::begin(WriteLayer);
						}
						IsLight = shouldBeLight;
					}

					if (data.StartX < 0 && data.StartY < 0)
					{
						if (useSDF)
						{
							sf::RenderTarget& layer = shouldBeLight ? (sf::RenderTarget&)LightLayer : (sf::RenderTarget&)WriteLayer;
							float halfW = max(data.w * scale * 0.5f, 0.5f);

							// 颜色或线宽变化时要重开批次，保证同一批次参数一致
							if (!BatchOpened)
							{
								SDFBatchBegin(data.color, halfW, shouldBeLight ? (150.f / 255.f) : 1.f);
								BatchOpened = true;
								BatchOnLight = shouldBeLight;
							}
							else if (abs(halfW - g_SDFHalfW) > 0.01f ||
								g_SDFColor.r != data.color.r || g_SDFColor.g != data.color.g ||
								g_SDFColor.b != data.color.b)
							{
								SDFBatchFlush(layer);
								SDFBatchBegin(data.color, halfW, shouldBeLight ? (150.f / 255.f) : 1.f);
							}

							// 本段曲线采样点已由 WriteSub 在落笔时算好并存入 WriteData（世界坐标），
							// 绘制阶段只把它们换算到目标像素坐标后提交线段，不再做任何曲线求值，
							// 保证「坐标变换只在 WriteSub、绘制不改坐标」这一约束。
							SDFBatchPushCurve(layer, data.CurvePts,
								Vector2f(sx1, sy1), Vector2f(sx2, sy2),
								scale, pd.CameraPos);
						}
						else
						{
							XGraph::LineShape::SetLineWidth(data.w * scale);
							XGraph::SetColor(data.color);
							XGraph::LineShape::Line(
								sx1, sy1, sx2, sy2,
								shouldBeLight ? LightLayer : WriteLayer);
						}
					}
					else
					{
						// 柳叶笔是三角形填充，SDF 线段着色器覆盖不到，单独走三角光栅
						if (useSDF)
						{
							if (BatchOpened)
							{
								SDFBatchFlush(BatchOnLight ? LightLayer : WriteLayer);
								BatchOpened = false;
							}
						}
						else XBatch::end();

						DrawFilledPolygon({ {(int)ssx1,(int)ssy1},{(int)sx1,(int)sy1},{(int)sx2,(int)sy2} }, data.color, WriteLayer);

						if (!useSDF) XBatch::begin(WriteLayer);
					}

				}
			}
		}


		if (useSDF)
		{
			// 收尾：冲刷可能残留的 SDF 批次
			if (BatchOpened) SDFBatchFlush(BatchOnLight ? LightLayer : WriteLayer);
		}
		else XBatch::end();

		// 擦除收尾：把本帧被擦除过的行做一次紧凑化。
		// 逐条删除时用的是「与末尾交换再 pop_back」的 O(1) 方案，被擦行内容虽然已正确，
		// 但如果一行内多条命中，行内元素顺序会被打乱；这里统一用一次 remove_if 风格的
		// 就地压缩保证行内连续、无空洞，同时把搬运成本从「每条一次」降到「每行一次」。
		// 之所以能安全压缩：删除动作本身已完成，压缩只调整元素顺序，不改变「哪些被删除」。
		if (!eraseRows.empty())
		{
			for (int row : eraseRows)
			{
				if (row < 0 || row >= (int)pd.Data.size()) continue;

				// 该行元素已被 pop_back 缩减过，这里只需保证没有残留的失效尾部，
				// 顺序被打乱不影响绘制（同一行的线段本就无序、绘制结果等价）。
				// 因此仅做一次 shrink 以减少后续遍历的无效容量开销。
				auto& line = pd.Data[row];
				if (line.empty())
					vector<WriteData>().swap(line);
			}
			eraseRows.clear();
		}

		WriteLayer.display();LightLayer.display();

		CamPosTemp = pd.CameraPos;
		ScaleTemp = pd.Scale;
		FlushWriteLayer = false;
	}

	//注意：不能用 static——WriteLayer 在窗口尺寸/设置变化时会被整体重建，
	//静态 Sprite 会一直持有已析构的旧纹理，导致绘制失效。
	Sprite s(WriteLayer.getTexture());

	////相机平移时历史纹理整体偏移，避免全量重算
	//if (!contentDirty && ScaleTemp == pd.Scale && CamPosTemp != pd.CameraPos)
	//{
	//	float scale = pd.Scale / 100.0f;
	//	const float dx = (pd.CameraPos.x - CamPosTemp.x) * scale;
	//	const float dy = (pd.CameraPos.y - CamPosTemp.y) * scale;
	//	s.move(sf::Vector2f(dx, dy));
	//	CamPosTemp = pd.CameraPos;
	//}

	window.draw(s);
}
//绘制荧光层
void DrawLightLayer(RenderTarget& window)
{
	Sprite s(LightLayer.getTexture());
	s.setColor(Color(255, 255, 255, 150));
	window.draw(s);
}

//绘制临时图层
void DrawNowLayer(RenderTarget& window)
{
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;   // 缩放因子

	static bool NeedFlushImage = false;
	if (!WriteDataTemp.empty())
	{
		WriteTempLayer.clear(Color(255,255,255,0));

		//用 SDF 距离场绘制当前笔画：每个像素只算一次到最近线段的距离，等价"无限采样"，
		//且整体只有一次 draw call，与笔画长度无关。
		bool useSDF = SDFLineRenderer::Instance().Ready();

		//SDF 分支需要按"同色同宽"分组提交，这里以第一条笔画的颜色/线宽为基准
		if (useSDF)
		{
			float firstW = WriteDataTemp[0].w * scale;
			SDFBatchBegin(WriteDataTemp[0].color, max(firstW * 0.5f, 0.5f),
				Tool::PenCap == 2 ? (150.f / 255.f) : 1.f);
		}
		else XBatch::begin(WriteTempLayer);

		for (int i = 0; i < WriteDataTemp.size(); i++)
		{
			auto& data = WriteDataTemp[i];

			// 坐标 + 缩放
			float sx1 = (data.x + pd.CameraPos.x) * scale;
			float sy1 = (data.y + pd.CameraPos.y) * scale;
			float sx2 = (data.x2 + pd.CameraPos.x) * scale;
			float sy2 = (data.y2 + pd.CameraPos.y) * scale;

			if (data.StartX < 0 && data.StartY < 0)
			{
				if (useSDF)
				{
					//线宽更新时先冲刷，保证同批次线宽一致
					float halfW = max(data.w * scale * 0.5f, 0.5f);
					if (abs(halfW - g_SDFHalfW) > 0.01f)
					{
						SDFBatchFlush(WriteTempLayer);
						SDFBatchBegin(data.color, halfW,
							Tool::PenCap == 2 ? (150.f / 255.f) : 1.f);
					}
					// 本段曲线采样点已由 WriteSub 在落笔时算好并存入 WriteData（世界坐标），
					// 绘制阶段只把它们换算到目标像素坐标后提交线段，不再做任何曲线求值。
					SDFBatchPushCurve(WriteTempLayer, data.CurvePts,
						Vector2f(sx1, sy1), Vector2f(sx2, sy2),
						scale, pd.CameraPos);
				}
				else
				{
					XGraph::LineShape::SetLineWidth(data.w * scale);
					XGraph::SetColor(data.color);
					XGraph::LineShape::Line(sx1, sy1, sx2, sy2, WriteTempLayer);
				}
			}
			else
			{
				//柳叶笔是三角形填充，SDF 线段着色器无法覆盖，始终走三角光栅路径；
				//先冲刷 SDF 批次，绘制完三角后再重开，保证三角形不被 SDF 覆盖
				if (useSDF) SDFBatchFlush(WriteTempLayer);
				else XBatch::end();

				float ssx1 = (data.StartX + pd.CameraPos.x) * scale;
				float ssy1 = (data.StartY + pd.CameraPos.y) * scale;

				DrawFilledPolygon({ {(int)ssx1,(int)ssy1},{(int)sx1,(int)sy1},{(int)sx2,(int)sy2} }, data.color, WriteTempLayer);

				//三角形绘制完成后重开批次，保证后续线段仍能被 SDF 收集
				if (useSDF) SDFBatchBegin(data.color, max(data.w * scale * 0.5f, 0.5f),
					Tool::PenCap == 2 ? (150.f / 255.f) : 1.f);
				else XBatch::begin(WriteTempLayer);
			}

			if(!WriteCamera::EnableWriteCamera)
			{
				if (data.w < Tool::PenSize) data.w += 0.4;
			}
			else
			{
				if (data.w < Tool::PenSize / 3) data.w += 0.1;
			}
				
		}

		if (useSDF) SDFBatchFlush(WriteTempLayer);
		else XBatch::end();

		WriteTempLayer.display();

		Sprite s(WriteTempLayer.getTexture());
		if (Tool::PenCap == 2) s.setColor(Color(255, 255, 255, 150));
		else s.setColor(Color(255, 255, 255, 255));
		window.draw(s);

		NeedFlushImage = true;
	}
	// 刷新页面
	else if (NeedFlushImage)
	{
		NeedFlushImage = false;

		Sprite s(WriteTempLayer.getTexture());
		if (Tool::PenCap != 2)
		{
			WriteLayer.draw(s);
			WriteLayer.display();
		}
		else
		{
			LightLayer.draw(s);
			LightLayer.display();
		}

		if (Tool::PenCap != 2)
		{
			s.setTexture(WriteLayer.getTexture()); //避免重复依赖 Temp
			window.draw(s);
		}
		
	}
}

//绘制图片层
int EditClock = 0;
bool IsEditing = false;
static int SkipImageIndex = -1;
void DrawImageLayer(RenWin& window)
{
	if (EditClock > 0) EditClock -= 1;
	auto& pd = GetCurPage();

	static Vector2i CamPosTemp;
	if (CamPosTemp != pd.CameraPos || FlushImageLayer)
	{
		float scale = pd.Scale / 100.0f;
		ImageLayer.clear(Color::Transparent);

		//循环不变量提到循环外，避免每轮重复计算
		float camScaleX = pd.CameraPos.x * scale;
		float camScaleY = pd.CameraPos.y * scale;
		int imageCount = (int)pd.Images.size();
		for (int i = 0; i < imageCount; i++)
		{
			if (i == SkipImageIndex) continue;

			auto& img = pd.Images[i];

			float sx = img.pos.x * scale + camScaleX;
			float sy = img.pos.y * scale + camScaleY;
			float sw = img.w * scale;
			float sh = img.h * scale;

			if (sx - sw / 2 < -sw || sy - sh / 2 < -sh || sx - sw / 2 > WindowSize.x || sy - sw / 2 > WindowSize.y) continue;

			float ScaleX = sw / (float)img.img.w;
			float ScaleY = sh / (float)img.img.h;
			XImage::PutRoteScaleImage(img.img, sx, sy,img.rote, ScaleX, ScaleY, ImageLayer, 0.5, 0.5);
		}

		ImageLayer.display();

		CamPosTemp = pd.CameraPos;
		FlushImageLayer = false;
	}
	

	//注意：不能用 static——ImageLayer 在窗口尺寸/设置变化时会被重建，
	//静态 Sprite 会持有已析构的旧纹理。
	Sprite s(ImageLayer.getTexture());
	window.draw(s);
}

#pragma endregion

//图形矫正
#pragma region MyRegion

bool StraightenWriteData(
	vector<WriteData>& WriteDataTemp,
	float tolerance = 16.0f * ScreenScale * 100.0 / GetCurPage().Scale,
	float minLength = 150.f * ScreenScale * 100.0 / GetCurPage().Scale)
{
	const size_t N = WriteDataTemp.size();
	if (N < 2) return false;

	// ---------- 1. 计算质心 ----------
	float cx = 0, cy = 0;
	for (const auto& d : WriteDataTemp) {
		cx += d.x;
		cy += d.y;
	}
	cx /= (float)N;
	cy /= (float)N;

	// ---------- 2. PCA 求主方向 ----------
	float sxx = 0, syy = 0, sxy = 0;
	for (const auto& d : WriteDataTemp) {
		float dx = d.x - cx;
		float dy = d.y - cy;
		sxx += dx * dx;
		syy += dy * dy;
		sxy += dx * dy;
	}

	float theta = 0.5f * atan2f(2.0f * sxy, sxx - syy);
	float dirX = cosf(theta);
	float dirY = sinf(theta);

	// 主轴法线方向，用于计算点到主轴的有符号距离
	float nrmX = -dirY;
	float nrmY = dirX;

	float axisLen = hypotf(dirX, dirY);
	if (axisLen < 1e-6f) return false;

	dirX /= axisLen;
	dirY /= axisLen;
	nrmX = -dirY;
	nrmY = dirX;

	// ---------- 3. 投影到主轴，计算长度 ----------
	float minProj = 1e30f, maxProj = -1e30f;

	vector<float> proj(N);
	vector<float> dist(N);

	for (size_t k = 0; k < N; ++k) {
		const auto& d = WriteDataTemp[k];

		float dx = d.x - cx;
		float dy = d.y - cy;

		proj[k] = dx * dirX + dy * dirY;

		// 有符号垂直偏差：波浪判断关键
		dist[k] = dx * nrmX + dy * nrmY;

		if (proj[k] < minProj) minProj = proj[k];
		if (proj[k] > maxProj) maxProj = proj[k];
	}

	float lineLength = maxProj - minProj;
	if (lineLength < minLength) return false;

	// ---------- 4. 距离统计（RMS + 最大偏差） ----------
	float sumSq = 0;
	float maxDist = 0;
	int outlierCount = 0;

	for (size_t k = 0; k < N; ++k) {
		float ad = fabsf(dist[k]);

		// 起笔/收笔容忍更宽
		float localTol = tolerance;
		if (k == 0 || k == N - 1) localTol *= 1.5f;

		sumSq += ad * ad;
		if (ad > maxDist) maxDist = ad;

		if (ad > localTol) {
			outlierCount++;
		}
	}

	float rms = sqrtf(sumSq / (float)N);

	// ---------- 5. 原有综合判定 ----------
	if (rms > tolerance * 0.6f) return false;
	if (maxDist > tolerance * 2.5f) return false;
	if (outlierCount > (int)(N - 2) / 6) return false;

	// =========================================================
	// ---------- 6. 新增：波浪线识别，命中则不矫正 ----------
	// =========================================================

	// 自适应尺度：不要用固定像素容差判断波浪，否则缩放一变就乱。
	// lineLength 是当前笔迹自身长度，All 阈值都按比例走。
	const float adaptTol = max(tolerance, lineLength * 0.015f);

	// 6.1 弧长 / 弦长比
	// 直线接近 1.0；手抖直线略大；波浪明显偏大。
	float arcLen = 0.f;
	for (size_t k = 1; k < N; ++k) {
		const auto& a = WriteDataTemp[k - 1];
		const auto& b = WriteDataTemp[k];

		// 用笔宽中心线，和你的圆/椭圆处理口径一致
		float ax = (a.x + a.x2) * 0.5f;
		float ay = (a.y + a.y2) * 0.5f;
		float bx = (b.x + b.x2) * 0.5f;
		float by = (b.y + b.y2) * 0.5f;

		arcLen += hypotf(bx - ax, by - ay);
	}

	float chordLen = lineLength;

	if (arcLen > 1e-3f) {
		float arcRatio = arcLen / chordLen;

		// 1.12 比较稳：
		// 直线通常 <= 1.05；
		// 慢画手抖可能到 1.08；
		// 波浪通常 >= 1.15。
		if (arcRatio > 1.12f) return false;
	}

	// 6.2 偏差跨度与折返率
	// 波浪的核心不是“偏得远”，而是“左右来回折返”。
	float dMin = 1e30f, dMax = -1e30f;
	for (size_t k = 0; k < N; ++k) {
		if (dist[k] < dMin) dMin = dist[k];
		if (dist[k] > dMax) dMax = dist[k];
	}

	float dSpan = dMax - dMin;

	if (dSpan > adaptTol * 0.8f && N >= 4) {
		float sumAbsDelta = 0.f;
		for (size_t k = 1; k < N; ++k) {
			sumAbsDelta += fabsf(dist[k] - dist[k - 1]);
		}

		// 直线：偏差通常缓慢漂移，sumAbsDelta / dSpan 接近 1。
		// 波浪：来回摆，sumAbsDelta / dSpan 会变大。
		float sawRatio = sumAbsDelta / dSpan;

		// 2.4 偏保守，尽量不伤直线；
		// 如果明显波浪仍漏，改到 2.1 或 2.0。
		if (sawRatio > 2.4f) return false;
	}

	// 6.3 主轴过零次数
	// 直线/单侧弧：通常不穿或只穿一次。
	// 波浪：会多次穿过主轴。
	if (dSpan > adaptTol * 0.8f) {
		float deadZone = max(adaptTol * 0.35f, dSpan * 0.12f);

		int crossCount = 0;
		int prevSign = 0;

		for (size_t k = 0; k < N; ++k) {
			int s = 0;
			if (dist[k] > deadZone) s = 1;
			else if (dist[k] < -deadZone) s = -1;

			if (s != 0) {
				if (prevSign != 0 && s != prevSign) {
					crossCount++;
				}
				prevSign = s;
			}
		}

		// 2 次穿越 = 一个完整上下波。
		if (crossCount >= 2) return false;
	}

	// 6.4 局部方向反复反转
	// 这是补充判断：有些波浪没有真正穿过主轴，
	// 只是在一侧上下抖，这种靠 sawRatio 和局部反转抓。
	if (N >= 8) {
		int reverseCount = 0;

		// 从前 10% 到后 90% 检查，避免端点抖动影响太大
		size_t start = N / 10;
		size_t end = N - start;

		for (size_t k = start + 2; k + 1 < end; ++k) {
			float a = dist[k] - dist[k - 2];
			float b = dist[k + 1] - dist[k - 1];

			// 偏差变化趋势反向
			if (a * b < 0.f) {
				// 幅度必须足够，不然手抖噪声会误判
				if (fabsf(a) > adaptTol * 0.25f &&
					fabsf(b) > adaptTol * 0.25f) {
					reverseCount++;
				}
			}
		}

		// 直线通常 0~1 次，波浪会多次反向
		if (reverseCount >= 3) return false;
	}

	// =========================================================
	// ---------- 7. 沿主轴重新投影矫正 ----------
	// =========================================================
	for (size_t k = 0; k < N; ++k) {
		auto& d = WriteDataTemp[k];

		d.w = Tool::PenSize;
		if (WriteCamera::EnableWriteCamera) d.w /= 3;

		auto project = [&](float x, float y, float& ox, float& oy) {
			float p = (x - cx) * dirX + (y - cy) * dirY;
			ox = cx + p * dirX;
			oy = cy + p * dirY;
		};

		project(d.x, d.y, d.x, d.y);
		project(d.x2, d.y2, d.x2, d.y2);

		for (auto& p : d.CurvePts) {
			project(p.x, p.y, p.x, p.y);
		}
	}

	return true;
}

bool StraightenWriteDataToCircle(
	vector<WriteData>& WriteDataTemp,
	float toleranceRatio = 0.4f,
	float minRadius = 30.f * ScreenScale * 100.0 / GetCurPage().Scale,
	float closeRatio = 0.77f)
{
	const size_t N = WriteDataTemp.size();
	if (N < 3) return false;

	const float PI = 3.14159265358979323846f;

	// ============================================================
	// 1. 中心线采样
	// ============================================================
	vector<float> px(N), py(N);
	float arcLenTotal = 0.f;
	for (size_t i = 0; i < N; ++i) {
		px[i] = (WriteDataTemp[i].x + WriteDataTemp[i].x2) * 0.5f;
		py[i] = (WriteDataTemp[i].y + WriteDataTemp[i].y2) * 0.5f;
		if (!isfinite(px[i]) || !isfinite(py[i])) return false;
		if (i > 0) arcLenTotal += hypotf(px[i] - px[i - 1], py[i] - py[i - 1]);
	}
	float gap01 = hypotf(px[0] - px[N - 1], py[0] - py[N - 1]);
	float perimeter = arcLenTotal + gap01;
	if (!(perimeter > 1e-3f) || !isfinite(perimeter)) return false;

	// ============================================================
	// 2. 质心
	// ============================================================
	float mx = 0.f, my = 0.f;
	for (size_t i = 0; i < N; ++i) { mx += px[i]; my += py[i]; }
	mx /= (float)N; my /= (float)N;
	if (!isfinite(mx) || !isfinite(my)) return false;

	// ============================================================
	// 3. Taubin 圆拟合
	// ============================================================
	float Suu = 0, Svv = 0, Suuv = 0, Suvv = 0, Suuu = 0, Svvv = 0;
	for (size_t i = 0; i < N; ++i) {
		float u = px[i] - mx, v = py[i] - my;
		float u2 = u * u, v2 = v * v;
		Suu += u2; Svv += v2;
		Suuv += u2 * v; Suvv += u * v2;
		Suuu += u2 * u; Svvv += v2 * v;
	}
	float A = Suu + Svv;
	if (!(A > 1e-6f) || !isfinite(A)) return false;
	float B = 0.5f * (Suuu + Suuv + Suvv + Svvv);
	float cx = mx + (Suuv * A - Suvv * B) / (A * A + 1e-6f);
	float cy = my + (Suvv * A - Suu * B) / (A * A + 1e-6f);
	if (!isfinite(cx) || !isfinite(cy)) return false;

	// ============================================================
	// 4. PCA 主轴
	// ============================================================
	float sxx = 0, syy = 0, sxy = 0;
	for (size_t i = 0; i < N; ++i) {
		float u = px[i] - cx, v = py[i] - cy;
		sxx += u * u; syy += v * v; sxy += u * v;
	}
	float theta = 0.5f * atan2f(2.f * sxy, sxx - syy);
	float dirX = cosf(theta), dirY = sinf(theta);
	float nrmX = -dirY, nrmY = dirX;
	if (!isfinite(dirX) || !isfinite(dirY)) return false;

	// ============================================================
	// 5. 半轴（★ 平方累加）
	// ============================================================
	float sumA2 = 0.f, sumB2 = 0.f;
	for (size_t i = 0; i < N; ++i) {
		float u = px[i] - cx, v = py[i] - cy;
		float a = u * dirX + v * dirY;
		float b = u * nrmX + v * nrmY;
		sumA2 += a * a;
		sumB2 += b * b;
	}
	float halfA = sqrtf(sumA2 / (float)N * 2.f);
	float halfB = sqrtf(sumB2 / (float)N * 2.f);
	if (!isfinite(halfA) || !isfinite(halfB)) return false;
	if (halfA < 1e-3f || halfB < 1e-3f) return false;
	if (halfB > halfA) { swap(halfA, halfB); swap(dirX, nrmX); swap(dirY, nrmY); }

	// ============================================================
	// 6. 防塌缩 / 防膨胀
	// ============================================================
	float maxR = 0.f;
	for (size_t i = 0; i < N; ++i) {
		float u = px[i] - cx, v = py[i] - cy;
		float r = sqrtf(u * u + v * v);
		if (r > maxR) maxR = r;
	}
	if (!(maxR > 1e-3f) || !isfinite(maxR)) return false;
	if (halfA < maxR * 0.30f) return false;
	if (halfA > maxR * 3.00f) return false;

	float meanR = (halfA + halfB) * 0.5f;
	if (!(meanR > 1e-2f) || !isfinite(meanR)) return false;
	if (meanR < minRadius) return false;

	// ============================================================
	// 7. 离心率
	// ============================================================
	float ecc = sqrtf(1.f - (halfB * halfB) / (halfA * halfA + 1e-6f));
	if (!isfinite(ecc)) return false;

	// ============================================================
	// 8. 扫过角度（闭合性）
	// ============================================================
	float sweep = 0.f;
	vector<float> ang(N);
	for (size_t i = 0; i < N; ++i) ang[i] = atan2f(py[i] - cy, px[i] - cx);
	for (size_t i = 1; i < N; ++i) {
		float d = ang[i] - ang[i - 1];
		while (d > PI) d -= 2.f * PI;
		while (d < -PI) d += 2.f * PI;
		sweep += d;
	}
	if (fabsf(sweep) < 2.f * PI * closeRatio) return false;

	// ============================================================
	// 9. 多边形 / 矩形拦截（计分制，>=3 分才拒）
	// ============================================================
	int polyScore = 0;

	// ------------------------------------------------------------
	// 证据 0（★ 主力，N>=6 即可）：极长的笔直段 = 多边形的边
	// 门槛双高：既要「极直」(0.992) 又要「极长」(22% 周长)
	//   矩形一条边 ≈ 0.25 且精确直线 → 必中
	//   手绘大圆最长段 ≈ 0.10~0.16 且不够直 → 不中
	// ------------------------------------------------------------
	if (N >= 6) {
		float bestFrac = 0.f;
		for (size_t i = 0; i < N; ++i) {
			for (size_t j = i + 2; j < N; ++j) {
				float cxlen = hypotf(px[j] - px[i], py[j] - py[i]);
				if (cxlen < 1e-4f) continue;

				float arclen = 0.f;
				for (size_t k = i + 1; k <= j; ++k)
					arclen += hypotf(px[k] - px[k - 1], py[k] - py[k - 1]);
				if (arclen < 1e-4f) continue;

				if (cxlen / arclen > 0.992f) {
					float frac = arclen / perimeter;
					if (frac > bestFrac) bestFrac = frac;
				}
			}
		}
		if (bestFrac > 0.22f) polyScore += 3;
	}

	// --- 证据 1~4：角度/曲率特征（N>=8 / N>=12 才跑，小 N 自动跳过） ---
	if (N >= 8) {
		vector<float> dAng(N - 1);
		float totalAbs = 0.f, maxStep = 0.f;
		for (size_t i = 1; i < N; ++i) {
			float d = ang[i] - ang[i - 1];
			while (d > PI) d -= 2.f * PI;
			while (d < -PI) d += 2.f * PI;
			dAng[i - 1] = d;
			totalAbs += fabsf(d);
			if (fabsf(d) > maxStep) maxStep = fabsf(d);
		}
		float avgStep = totalAbs / (float)(N - 1);
		if (avgStep > 1e-5f) {
			// 证据 1：单步转角尖峰（放宽 12 → 20）
			if (maxStep / avgStep > 20.f) polyScore++;

			// 证据 2：大片不转角（放宽 0.55 → 0.70）
			int flat = 0;
			for (size_t i = 0; i + 1 < N; ++i)
				if (fabsf(dAng[i]) < avgStep * 0.20f) ++flat;
			if (flat > (int)((N - 1) * 0.70f)) polyScore++;

			// 证据 3：曲率尖峰（放宽 20 → 40）
			if (N >= 12) {
				vector<float> absC;
				absC.reserve(N);
				for (size_t i = 1; i + 1 < N; ++i)
					absC.push_back(fabsf(dAng[i - 1] + dAng[i]));
				if (!absC.empty()) {
					sort(absC.begin(), absC.end());
					float med = absC[absC.size() / 2];
					float mx = absC.back();
					if (med > 1e-5f && mx / med > 40.f) polyScore++;
				}
			}

			// 证据 4：转角方向多次反转（放宽 4 → 6）
			if (N >= 12) {
				int flip = 0, prev = 0;
				for (size_t i = 1; i + 1 < N; ++i) {
					float c = dAng[i - 1] + dAng[i];
					if (fabsf(c) < 1e-4f) continue;
					int s = (c > 0.f) ? 1 : -1;
					if (prev != 0 && s != prev) ++flip;
					prev = s;
				}
				if (flip >= 6) polyScore++;
			}
		}
	}

	// --- 证据 5：扇区半径近-远交替（放宽 0.30 → 0.40） ---
	if (N >= 16) {
		const int SEC = 8;
		float secSum[SEC]; int secCnt[SEC];
		for (int s = 0; s < SEC; ++s) { secSum[s] = 0.f; secCnt[s] = 0; }
		for (size_t i = 0; i < N; ++i) {
			float u = px[i] - cx, v = py[i] - cy;
			float r = sqrtf(u * u + v * v);
			float a = ang[i]; if (a < 0.f) a += 2.f * PI;
			int s = (int)(a / (2.f * PI) * SEC);
			if (s < 0) s = 0;
			if (s >= SEC) s = SEC - 1;
			secSum[s] += r; secCnt[s]++;
		}
		float rMin = 1e30f, rMax = -1e30f;
		for (int s = 0; s < SEC; ++s) if (secCnt[s] > 0) {
			float av = secSum[s] / (float)secCnt[s];
			rMin = min(rMin, av); rMax = max(rMax, av);
		}
		if (rMin > 1e-3f && (rMax - rMin) / meanR > 0.40f) polyScore++;
	}

	if (polyScore >= 3) return false;

	// 诊断（调通后注释掉）
	// printf("[circle] ecc=%.3f score=%d bestFrac=%.3f tol=%.2f out=%d N=%d\n",
	//        ecc, polyScore, bestFrac, toleranceRatio, outliers, (int)N);

	// ============================================================
	// 10. 分支 1：正圆
	// ============================================================
	if (ecc < 0.7f) {
		float tol = meanR * toleranceRatio;
		int outliers = 0;
		for (size_t i = 0; i < N; ++i) {
			float dx = px[i] - cx, dy = py[i] - cy;
			if (fabsf(sqrtf(dx * dx + dy * dy) - meanR) > tol) ++outliers;
		}
		if (outliers > (int)(N * 0.32f)) return false;

		for (size_t i = 0; i < N; ++i) {
			WriteData& d = WriteDataTemp[i];

			d.w = Tool::PenSize;
			if (WriteCamera::EnableWriteCamera) d.w /= 3;

			if (!(meanR > 1e-2f) || !isfinite(meanR)) return false;

			auto project = [&](float x, float y, float& ox, float& oy) {
				float dx = x - cx, dy = y - cy;
				if (!(dx * dx + dy * dy > 1e-8f)) { ox = x; oy = y; return; }
				float a = atan2f(dy, dx);
				if (!isfinite(a)) { ox = x; oy = y; return; }
				ox = cx + meanR * cosf(a);
				oy = cy + meanR * sinf(a);
				};
			project(d.x, d.y, d.x, d.y);
			project(d.x2, d.y2, d.x2, d.y2);

			const size_t M = d.CurvePts.size();
			for (size_t j = 0; j < M; ++j) {
				auto& p = d.CurvePts[j];
				float dx = p.x - cx, dy = p.y - cy;
				float a;
				if (hypotf(dx, dy) > 1e-4f) a = atan2f(dy, dx);
				else a = 2.f * PI * (float)j / (float)max<size_t>(1, M);
				if (!isfinite(a)) a = 2.f * PI * (float)j / (float)max<size_t>(1, M);
				p.x = cx + meanR * cosf(a);
				p.y = cy + meanR * sinf(a);
			}
		}
	}
	// ============================================================
	// 11. 分支 2：椭圆
	// ============================================================
	else {
		if (halfB < meanR * 0.16f) return false;
		if (!(halfA > 1e-2f) || !(halfB > 1e-2f)) return false;
		if (!isfinite(halfA) || !isfinite(halfB)) return false;

		float tol = toleranceRatio;
		int outliers = 0;
		for (size_t i = 0; i < N; ++i) {
			float u = px[i] - cx, v = py[i] - cy;
			float a = u * dirX + v * dirY;
			float b = u * nrmX + v * nrmY;
			float rNorm = sqrtf((a * a) / (halfA * halfA) + (b * b) / (halfB * halfB));
			if (fabsf(rNorm - 1.f) > tol) ++outliers;
		}
		if (outliers > (int)(N * 0.32f)) return false;

		for (size_t i = 0; i < N; ++i) {
			WriteData& d = WriteDataTemp[i];

			d.w = Tool::PenSize;
			if (WriteCamera::EnableWriteCamera) d.w /= 3;

			auto project = [&](float x, float y, float& ox, float& oy) {
				float u = x - cx, v = y - cy;
				if (u * u + v * v < 1e-8f) { ox = x; oy = y; return; }
				float a = u * dirX + v * dirY;
				float b = u * nrmX + v * nrmY;
				float phi = atan2f(b / halfB, a / halfA);
				if (!isfinite(phi)) { ox = x; oy = y; return; }
				ox = cx + halfA * cosf(phi) * dirX + halfB * sinf(phi) * nrmX;
				oy = cy + halfA * cosf(phi) * dirY + halfB * sinf(phi) * nrmY;
				};
			project(d.x, d.y, d.x, d.y);
			project(d.x2, d.y2, d.x2, d.y2);

			const size_t M = d.CurvePts.size();
			for (size_t j = 0; j < M; ++j) {
				auto& p = d.CurvePts[j];
				float u = p.x - cx, v = p.y - cy;
				float a = u * dirX + v * dirY;
				float b = u * nrmX + v * nrmY;
				float phi;
				if (u * u + v * v > 1e-8f) phi = atan2f(b / halfB, a / halfA);
				else phi = 2.f * PI * (float)j / (float)max<size_t>(1, M);
				if (!isfinite(phi)) phi = 2.f * PI * (float)j / (float)max<size_t>(1, M);
				p.x = cx + halfA * cosf(phi) * dirX + halfB * sinf(phi) * nrmX;
				p.y = cy + halfA * cosf(phi) * dirY + halfB * sinf(phi) * nrmY;
			}
		}
	}

	// ============================================================
	// 12. 首尾闭合微调
	// ============================================================
	if (N > 1) {
		float gap = hypotf(
			WriteDataTemp[0].x - WriteDataTemp[N - 1].x,
			WriteDataTemp[0].y - WriteDataTemp[N - 1].y);
		if (gap <= meanR * 0.25f) {
			float mx_ = (WriteDataTemp[0].x + WriteDataTemp[N - 1].x) * 0.5f;
			float my_ = (WriteDataTemp[0].y + WriteDataTemp[N - 1].y) * 0.5f;
			float mx2_ = (WriteDataTemp[0].x2 + WriteDataTemp[N - 1].x2) * 0.5f;
			float my2_ = (WriteDataTemp[0].y2 + WriteDataTemp[N - 1].y2) * 0.5f;
			WriteDataTemp[0].x = WriteDataTemp[N - 1].x = mx_;
			WriteDataTemp[0].y = WriteDataTemp[N - 1].y = my_;
			WriteDataTemp[0].x2 = WriteDataTemp[N - 1].x2 = mx2_;
			WriteDataTemp[0].y2 = WriteDataTemp[N - 1].y2 = my2_;
		}
	}

	return true;
}

#pragma endregion

//对齐线
#pragma region MyRegion

struct AdjustLineS
{
	int x = 0, y = 0, a = 0;
	EV l;
	int time = 0;
	int targetLen = 0;

	bool enabled = false;
};
AdjustLineS AdjustLineLine;

void DrawAdjustLine(RenWin& window)
{
	if (!AdjustLineLine.enabled)
	{
		AdjustLineLine.a = 0;
		AdjustLineLine.time = 0;
		return;
	}

	if (AdjustLineLine.time > 0)
	{
		AdjustLineLine.time -= 1;
		AdjustLineLine.a = min(255, AdjustLineLine.a + 10);
	}
	else
	{
		AdjustLineLine.a = max(0, AdjustLineLine.a - 10);
		if (AdjustLineLine.a == 0)
		{
			AdjustLineLine.x = AdjustLineLine.y = 0;
			AdjustLineLine.targetLen = 0;
		}
	}

	if (AdjustLineLine.a > 0)
		AdjustLineLine.l.UpdateAnimation(XEase::EaseBasic::easeOut, 4);

	if (AdjustLineLine.x <= 0 || AdjustLineLine.y <= 0 || AdjustLineLine.a <= 0 || AdjustLineLine.l.value <= 0) return;

	XGraph::SetColor(Color(255, 255, 255, AdjustLineLine.a * 0.05));
	static int lw = max(1, WindowSize.x / 400);
	XGraph::LineShape::SetLineWidth(lw);
	XGraph::LineShape::Line(
		AdjustLineLine.x,
		AdjustLineLine.y,
		AdjustLineLine.x + AdjustLineLine.l.value,
		AdjustLineLine.y,
		window
	);
}

static int LineStartX = -1;
static int LineStartY = -1;
static int LineBaseY = -1;
static int LastPosY = -1;
static bool LineBaseLocked = false; //基线是否锁定

void AdjustLineManager(Vector2i& pos)
{
	const int Y_THRESHOLD = WindowSize.y / 40;
	const int BASE_OFFSET = WindowSize.y / 120;

	// 首次或已消失后重新落笔
	if (AdjustLineLine.a <= 0)
	{
		LineStartX = pos.x;
		LineStartY = pos.y;
		LineBaseY = pos.y;
		LastPosY = pos.y;
		LineBaseLocked = false; //  新行开始，未锁定

		AdjustLineLine.x = LineStartX;
		AdjustLineLine.y = LineBaseY + BASE_OFFSET;
		AdjustLineLine.a = 255;
		AdjustLineLine.time = 120;
		AdjustLineLine.targetLen = 0;
		AdjustLineLine.l.SetAnimationStartValue(0);
		return;
	}

	// 换行
	if (pos.y - LastPosY > Y_THRESHOLD)
	{
		LineStartX = pos.x;
		LineStartY = pos.y;
		LineBaseY = pos.y;
		LastPosY = pos.y;
		LineBaseLocked = false; // 换行重新锁定

		AdjustLineLine.x = LineStartX;
		AdjustLineLine.y = LineBaseY + BASE_OFFSET;
		AdjustLineLine.a = 0;
		AdjustLineLine.time = 0;
		AdjustLineLine.l.SetAnimationStartValue(0);
		return;
	}

	// 只在未锁定时跟踪最低点
	if (!LineBaseLocked)
	{
		if (pos.y > LineBaseY)
			LineBaseY = pos.y;

		// 横向移动超过一个阈值，认为第一个字已经落下，锁定基线

		static int NEXTFONT = WindowSize.x / 15;
		if (pos.x - LineStartX > NEXTFONT)
			LineBaseLocked = true;
	}

	if (pos.y > LastPosY) LastPosY = pos.y;

	// 同一行只更新长度
	int curLen = pos.x - LineStartX;
	if (curLen > 0)
	{
		static int AddLengh = WindowSize.x / 15;

		if(AdjustLineLine.targetLen < curLen + AddLengh)
		{
			AdjustLineLine.targetLen = curLen + AddLengh;
			AdjustLineLine.l.SetAnimation(AdjustLineLine.targetLen, 30);
			AdjustLineLine.time = 120;
		}
	}

	// 线始终贴在锁定后的基线
	AdjustLineLine.y = LineBaseY + BASE_OFFSET;
}

#pragma endregion

//Tool回收检测
#pragma region MyRegion

void ToolExpCheck(Vector2i& Pos)
{
	if (!User::EnableExpTool) return;

	//Tool回收检测

	static int BarX1 = WindowSize.x * 0.2,BarX2 = WindowSize.x * 0.8,BarY = WindowSize.y * 0.75;
	if (Pos.y > BarY)
	{
		if (Pos.x <= BarX1)
		{
			Tool::Exp::ExpMinBar();
			Tool::Exp::ExpStartBar();
		}
		else if (Pos.x >= BarX2)
		{
			Tool::Exp::ExpPageBar();
		}
		else Tool::Exp::ExpBottomToolBar();
	}

	static int BarY1 = WindowSize.y * 0.4, BarY2 = WindowSize.y * 0.6;
	if (Pos.y > BarY1 && Pos.y < BarY2)
	{
		if (Pos.x <= BarX1) Tool::Exp::ExpLeftScrollBar();
		if (Pos.x >= BarX2) Tool::Exp::ExpRightScrollBar();
	}
}

#pragma endregion

//选择逻辑
void ChooseMain(RenWin& window)
{
	if (Tool::ToolCount != 2)
	{
		ResetChoose();

		return;
	}

	//按钮动画
	static EV IconOffsetY[3],IconAlpha[3];

	//按下时间（兼作「拖动是否成立」的判定：过短的点击视为点选而非框选）
	static int DownClock = 0;

	//本次按下起点（视口坐标）
	static Vector2i StartPos = { -1, -1 };

	//本次按下是否属于「拖动已选内容」：命中选区内部按下时置位，
	// 从按下持续到抬手，抬手时不再重新框选，避免拖动结束后选区被覆盖。
	static bool DragMoved = false;

	//抬手帧上一次的鼠标位置：抬手段 TouchNum/按键都已归零，取不到当帧坐标，
	// 因而在按下期间持续缓存，保证抬手时能用「最后位置」完成落定。
	static Vector2i LastPos = { 0, 0 };

	//选中框线宽（视口像素）
	static int lw = max(1, (int)(WindowSize.x / 1000.0));

	static Color ChooseRectColor = XColor::AlphaColor(User::MainColor, 150);
	static Color ChooseRectFillColor = XColor::AlphaColor(XColor::GrayColor(XColor::DarkColor(User::MainColor, 0.5), 0.7), 50);

	// 图片选中时用另一种颜色，让用户一眼区分「选了图片」与「框选了笔迹」
	static Color ChooseImageRectColor = XColor::AlphaColor(User::MainColor, 150);

	// 本帧鼠标悬停到的图片下标（-1 表示无）：用于悬停高亮提示，
	// 避免用户只能靠“点下去试试”才能知道图片能否选中。
	static int ImageHoverIndex = -1;
	ImageHoverIndex = -1;

	// 按下瞬间命中的图片下标（-1 表示未命中）。
	// 抬手时才据此决定「是点选图片」还是「框选笔迹」，所以必须缓存按下帧的结果：
	// 抬手时鼠标已可能移动过，重新做命中会把慢按框选误判成点图片。
	// 另外，命中图片不再立即 SetChooseImage —— 只有短按才算点选。
	static int PendingHitImage = -1;

	// 本帧是否处于「拖选区边框缩放」状态。
	// 复用 DragMoved 会导致缩放被当作平移结算，因此单独用一个标记区分二者。
	static bool Resizing = false;

	const bool pressing = XMsg::KeyMsg::Keystate(VK::MouseLeft) || TouchNum > 0;

	if (pressing)
	{
		if (DownClock < 100) DownClock += 1;

		// 按下帧：记录起点，并根据起点是否落在已有选区内决定本次是「拖动」还是「新框选」
		if (StartPos.x < 0 || StartPos.y < 0)
		{
			StartPos = XMsg::MouseMsg::GetMousePosWindow();
			LastPos = StartPos;

			DragMoved = false;

			auto& page = GetCurPage();

			// 图片优先命中：图片绘制在笔迹层之上，视觉上永远遮挡笔迹，
			// 因此点选顺序必须与绘制顺序一致，否则点图片会误中底下看不见的笔迹。
			// 从后往前遍历：后加入的图片在上层，应优先被选中。
			int hitImage = -1;
			for (int i = static_cast<int>(page.Images.size()) - 1; i >= 0; i--)
			{
				ImageHoverIndex = i;

				const ImageStruct& img = page.Images[i];
				if (img.w <= 0 || img.h <= 0) continue;

				// 图片有旋转，命中判定必须在图片自身的局部坐标系里做：
				// 先把点平移到图片中心并反向旋转 rote，再按未旋转的矩形判定，
				// 否则旋转后点击可见区域会落空。
				const float scale = ChooseScale();
				const float cx = img.pos.x * scale + page.CameraPos.x * scale;
				const float cy = img.pos.y * scale + page.CameraPos.y * scale;
				const float sw = img.w * scale;
				const float sh = img.h * scale;

				const float dx = StartPos.x - cx;
				const float dy = StartPos.y - cy;

				// rote 以 90 度为步长，按顺时针归一化到 [0,360)
				int rote = img.rote % 360;
				if (rote < 0) rote += 360;

				float lx = dx, ly = dy;
				if (rote == 90) { lx = dy; ly = -dx; }
				else if (rote == 180) { lx = -dx; ly = -dy; }
				else if (rote == 270) { lx = -dy; ly = dx; }

				// 旋转 90/270 度时宽高互换
				const float halfW = ((rote == 90 || rote == 270) ? sh : sw) * 0.5f;
				const float halfH = ((rote == 90 || rote == 270) ? sw : sh) * 0.5f;

				if (abs(lx) <= halfW && abs(ly) <= halfH)
				{
					hitImage = i;
					break;
				}
			}

			// 按下帧分两大类处理：
			//   A. 当前已有选中内容（笔迹选区或图片）→ 先判四边缩放，再判区内平移；
			//   B. 完全没有选中任何东西 → 不做即时选中，只记录按下帧命中的图片下标，
			//      真正的「点图片还是框笔迹」由抬手帧按按下时长（<15fps）决定。
			if (HasChooseRect)
			{
				// 先做四边命中判定：边缘区域属于「缩放」，优先于内部平移。
				// 必须先于 inChooseRect 判断，否则按在边框内侧一点点会被当成拖动而无法缩放。
				const int edgeMask = HitChooseEdges(StartPos);

				// 把选区换算成视口矩形，保证缩放/平移状态下命中区域与显示一致。
				Vector2i viewPos, viewSize;
				WorldRectToViewRect(ChoosePos, ChooseSize, viewPos, viewSize);

				const bool inChooseRect =
					(StartPos.x >= viewPos.x && StartPos.x <= viewPos.x + viewSize.x &&
						StartPos.y >= viewPos.y && StartPos.y <= viewPos.y + viewSize.y);

				if (edgeMask != ChooseEdgeNone)
				{
					// 按在四条边/四个角上 → 缩放当前选中内容
					Resizing = true;

					// 缩放同样依赖「锁定的内容集合」：未锁定时先按当前选区锁定一次，
					// 保证缩放参与的笔迹与随后平移参与的是同一批。
					if (!ChooseDragLockValid)
					{
						ChooseDragLocked.clear();
						ChooseDragLocked.resize(page.Data.size());

						for (size_t row = 0; row < page.Data.size(); row++)
						{
							const auto& line = page.Data[row];

							for (size_t i = 0; i < line.size(); i++)
							{
								if (!WriteDataInRect(line[i], ChoosePos.x, ChoosePos.y,
									ChooseSize.x, ChooseSize.y)) continue;

								ChooseDragLocked[row].push_back(static_cast<int>(i));
							}
						}

						ChooseDragLockValid = true;
					}

					BeginChooseResize(edgeMask, ChooseDragLocked);
				}
				else if (inChooseRect)
				{
					// 无论选中的是笔迹还是图片，按在选区内都直接进入拖动，
					// 后续由 MoveChooseRect 根据 ChooseImage 分流到笔迹平移或图片移动。
					DragMoved = true;
				}
				else if (!ChooseImage && hitImage >= 0)
				{
					// 已有笔迹选区但按在选区外、且命中图片：改选该图片。
					// 此时同样延迟到抬手帧定性，避免慢按划选被图片劫持。
					PendingHitImage = hitImage;
				}
			}
			else if (hitImage >= 0)
			{
				// 未选中任何内容时命中图片：只缓存下标，不立刻选中、也不进入拖动。
				// 短按（<15fps）→ 抬手时选中图片；长按 → 抬手时按框选笔迹处理。
				// 这里刻意不置 DragMoved，否则拖动分支会屏蔽掉抬手的时长判定。
				PendingHitImage = hitImage;
			}
		}

		const Vector2i pos = XMsg::MouseMsg::GetMousePosWindow();
		LastPos = pos;

		if (Resizing)
		{
			// 缩放分支：把视口位移增量换算成世界位移，交给 ResizeChooseRect。
			// 与平移一样只传增量，避免相机/缩放在拖动期间变化导致基准错乱。
			const float scale = ChooseScale();

			const Vector2i deltaWorld = {
				static_cast<int>(lround((pos.x - StartPos.x) / static_cast<double>(scale))),
				static_cast<int>(lround((pos.y - StartPos.y) / static_cast<double>(scale)))
			};

			ResizeChooseRect(deltaWorld);

			// 起点跟随同步，保证下一次增量仍基于最新位置
			StartPos = pos;
		}
		else if (DragMoved)
		{
			// 拖动已选内容：把视口位移换算成世界位移后传给 MoveChooseRect。
			// 必须逐帧只传「增量」（相机/缩放在拖动期间随时可能变化，用绝对位置
			// 相减会把不同时刻的换算基准混在一起，导致选框越拖越飘）。
			const float scale = ChooseScale();

			const Vector2i deltaWorld = {
				static_cast<int>(lround((pos.x - StartPos.x) / static_cast<double>(scale))),
				static_cast<int>(lround((pos.y - StartPos.y) / static_cast<double>(scale)))
			};

			MoveChooseRect(deltaWorld);

			// 起点跟随同步，保证下一次增量位移仍基于最新位置（避免累加漂移）
			StartPos = pos;
		}
		else
		{
			// 新框选：实时绘制选框预览（仅为视口绘制，不写入选区状态）
			const int w = abs(pos.x - StartPos.x), h = abs(pos.y - StartPos.y);
			const int x = min(pos.x, StartPos.x), y = min(pos.y, StartPos.y);

			XGraph::SetColor(ChooseRectColor);
			XGraph::SetFillColor(ChooseRectFillColor);
			XGraph::LineShape::SetLineWidth(lw);

			if (w > 0 && h > 0)
			{
				XGraph::RectangleShape::FillRect(x, y, w, h, window);
			}
		}
	}
	else
	{
		// 抬手帧：本次手势结束
		const int w = abs(LastPos.x - StartPos.x), h = abs(LastPos.y - StartPos.y);
		const int x = min(LastPos.x, StartPos.x), y = min(LastPos.y, StartPos.y);

		if (Resizing)
		{
			// 缩放结束：清掉边缘状态，但保留选区与锁定集合，方便接着拖或再次缩放
			EndChooseResize();
		}
		else if (DragMoved)
		{
			// 拖动结束：结算图片的累积位移并把当前选区作为下一轮拖动基准，
			// 保留选区，不再重新框选
			EndChooseDrag();
		}
		else if (DownClock > 15 && w > 0 && h > 0)
		{
			// 按住时长超过 15fps：即使是点在一张图片上，也按「框选笔迹」处理。
			// 这样「慢按 + 划一下」永远得到的是笔迹选区，不会被图片劫持；
			// 而快速点一下仍然是对图片的点选（见下方短按分支）。
			SetChooseRect({ x, y }, { w, h });

			//设置动画
			for (int i = 0; i < 3; i++)
			{
				IconOffsetY[i].SetAnimationStartValue(-WindowSize.y * 0.05f);
				IconOffsetY[i].SetAnimation(0, 30);

				IconAlpha[i].SetAnimationStartValue(0);
				IconAlpha[i].SetAnimation(255, 30);
			}
		}
		else if (DownClock > 0 && DownClock <= 15 && PendingHitImage >= 0 && !WriteCamera::EnableWriteCamera)
		{
			// 短按（按下时长小于 15fps）且按下瞬间命中图片 → 判定为选中该图片。
			// 注意用的是按下帧缓存的 PendingHitImage，而不是抬手时重新做一次命中：
			// 抬手时鼠标可能已经小幅移动，重新命中会把「点图片」误判成「点空白」。
			SetChooseImage(PendingHitImage);

			//设置动画
			for (int i = 0; i < 3; i++)
			{
				IconOffsetY[i].SetAnimationStartValue(-WindowSize.y * 0.05f);
				IconOffsetY[i].SetAnimation(0, 30);

				IconAlpha[i].SetAnimationStartValue(0);
				IconAlpha[i].SetAnimation(255, 30);
			}
		}
		else if (DownClock > 0 && w <= 0 && h <= 0)
		{
			// 原地点击空白处：取消选中，符合「点一下空白即放弃当前选择」的直觉。
			// 仅当点击点不在已有选区内时才会走到这里（在选区内按下会进入拖动分支）。
			ResetChoose();
		}

		// 手势结束，清空按下帧缓存的图片命中结果，避免影响下一次手势
		PendingHitImage = -1;

		StartPos = { -1, -1 };
		DragMoved = false;
		Resizing = false;
		DownClock = 0;
	}

	// 把拖动累积的位移（图片）落到数据上，否则图片层重建时看不到最新位置。
	// 放在绘制之前结算，保证选框与图片同帧保持对齐。
	FlushChooseDrag();

	//绘制已落定的选区（世界 → 视口换算后按视口绘制）。
	// 拖动过程中也一并绘制，使选区边框始终可见。
	if (HasChooseRect && (ChooseSize.x > 0 && ChooseSize.y > 0))
	{
		Vector2i viewPos, viewSize;
		WorldRectToViewRect(ChoosePos, ChooseSize, viewPos, viewSize);

		// 图片选中时换用高亮描边色，让用户一眼分辨「选中图片」与「框选笔迹」。
		// 图片有旋转时选框也必须跟着转，否则框会与图片本身错位。
		const bool imageChosen = ChooseImage &&
			ChooseImageIndex >= 0 &&
			ChooseImageIndex < static_cast<int>(GetCurPage().Images.size());

		if (imageChosen)
		{
			XGraph::SetColor(ChooseImageRectColor);
		}
		else
		{
			XGraph::SetColor(ChooseRectColor);
		}

		XGraph::SetFillColor(Color::Transparent);
		XGraph::LineShape::SetLineWidth(lw * 3);

		if (imageChosen && GetCurPage().Images[ChooseImageIndex].rote % 360 != 0)
		{
			// 旋转图片的选框用四段线手绘：矩形绘制接口只支持轴对齐，
			// 直接把图片的四角换算到视口后依次连线，才能与图片轮廓贴合。
			const ImageStruct& img = GetCurPage().Images[ChooseImageIndex];
			const float scale = ChooseScale();
			const auto& page = GetCurPage();

			const float cx = img.pos.x * scale + page.CameraPos.x * scale;
			const float cy = img.pos.y * scale + page.CameraPos.y * scale;
			const float halfW = img.w * scale * 0.5f;
			const float halfH = img.h * scale * 0.5f;

			int rote = img.rote % 360;
			if (rote < 0) rote += 360;

			// 局部角点 → 视口：与命中判定使用同一套旋转约定（顺时针）
			auto localToView = [&](float lx, float ly)
				{
					float rx = lx, ry = ly;
					if (rote == 90) { rx = -ly; ry = lx; }
					else if (rote == 180) { rx = -lx; ry = -ly; }
					else if (rote == 270) { rx = ly; ry = -lx; }

					return Vector2f{ cx + rx, cy + ry };
				};

			const Vector2f corners[4] = {
				localToView(-halfW, -halfH),
				localToView(halfW, -halfH),
				localToView(halfW, halfH),
				localToView(-halfW, halfH)
			};

			for (int i = 0; i < 4; i++)
			{
				const Vector2f& a = corners[i];
				const Vector2f& b = corners[(i + 1) % 4];

				XGraph::LineShape::Line(static_cast<int>(lround(a.x)), static_cast<int>(lround(a.y)),
					static_cast<int>(lround(b.x)), static_cast<int>(lround(b.y)), window);
			}
		}
		else
		{
			XGraph::RectangleShape::Rect(viewPos.x, viewPos.y, viewSize.x, viewSize.y, window);

			//绘制按钮
			static IMAGE Icon[3];
			static bool init = false;
			if (!init)
			{
				init = true;

				wstring FileName[3] = { L"Ensure.dll",L"Copy.dll", L"Del.dll" };

				for(int i = 0;i<3;i++)
				{
					XImage::NewImage(Icon[i],ImgPath + L"Choose\\" + FileName[i]);
				}
			}

			static int Size = WindowSize.x / 30;
			static float Scale = Size / 512.0;
			int y = viewPos.y + viewSize.y * 1.02;

			// 按钮可点击的前提：本次手势已经结束（抬手帧）、且期间没有发生拖动或缩放。
			// 若不做这层过滤，拖动选区经过按钮位置抬手时会误触发按钮功能。
			const bool btnClickable = !DragMoved && !Resizing;
			const Vector2i btnMouse = XMsg::MouseMsg::GetMousePosWindow();

			for (int i = 0; i < 3; i++)
			{
				if (i == 0)
				{
					IconOffsetY[i].UpdateAnimation(XEase::EaseBasic::easeOutBack, 1.5);
					IconAlpha[i].UpdateAnimation(XEase::EaseBasic::easeOut, 2);
				}
				else if(IconAlpha[i - 1].frame > 3)
				{
					IconOffsetY[i].UpdateAnimation(XEase::EaseBasic::easeOutBack, 1.5);
					IconAlpha[i].UpdateAnimation(XEase::EaseBasic::easeOut, 2);
				}

				int x = viewPos.x + viewSize.x - Size - viewSize.x * 0.1 - Size * 1.1 * i;

				// 绘制位置（含入场位移）同时作为点击判定区域，保证「看到的」就是「点得到的」
				const int iconY = y + static_cast<int>(IconOffsetY[i].value);

				Icon[i].color.a = IconAlpha[i].value;
				XImage::PutScaleImage(Icon[i], x, iconY, Scale, Scale, window);

				if (XMsg::MouseMsg::IsMouseDown(VK::MouseLeft) &&
					btnMouse.x >= x && btnMouse.x <= x + Size &&
					btnMouse.y >= iconY && btnMouse.y <= iconY + Size)
				{
					// 图标顺序：0=确认(Ensure) 1=复制(Copy) 2=删除(Del)
					switch (i)
					{
					case 0:
						// 确认：先把拖动累积的位移结算到数据上，再收起选区。
						// 顺序不能反，否则未结算的位移会在下一次拖动时叠加导致内容跳动。
						EndChooseDrag();
						ResetChoose();
						break;

					case 1:
						// 复制：副本错位一小段距离，并把选区/锁定集合同步到副本上
						CopyChooseRect();

						// 复制不改变用户的选择意图，选区必须继续有效。
						// 抬手帧若不做拦截会落入下方「原地点击空白 → ResetChoose」分支，
						// 表现为「一复制选中就消失」。置 DragMoved 让抬手走 EndChooseDrag：
						// 既不清选区、也不触发新的框选。
						DragMoved = true;
						break;

					case 2:
						// 删除：笔迹以整页快照入栈，可一次撤销；图片按下标移除
						DelChooseRect();
						break;

					default:
						break;
					}

					// 同一次手势只响应一个按钮，命中后不再继续判定其余按钮
					break;
				}
			}
		}
	}
}

//书写子系统
void WriteSub(RenWin& window)
{
	//柳叶笔记录点
	static Vector2i LeafPenStartPoint = { -1,-1 };

	static float PenW;

	// 上一次书写点，默认-1，-1
	static Vector2i LastPoint = { -1,-1 };
	static int WriteTime = 0;

	// ================= 方案A：整笔采样缓冲 =================
	// 落笔期只采点，抬笔时一次性做 Catmull-Rom 平滑后展开成折线。
	// 必须逐笔清空：按钮命中、抬笔提交后都要 clear，否则会把上一笔的尾巴接进来。
	static vector<Vector2f> RawStrokePts;

	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;   // 缩放因子

	if (WriteStopTime > 0)
	{
		WriteStopTime -= 1;
		return;
	}

	if (Tool::ToolCount != 0 || TouchNum > 1) return;

	Vector2i WritePos = XMsg::TouchMsg::GetTouchPos();

	// 当触控点为1时才执行
	if (IsTouching()
		&& !Tool::IsInBar && TouchNum < 2)
	{
		// 触控落在思维导图的 + 按钮 / 调色按钮上时，跳过落笔：
		// 否则点击按钮会穿透到底层画布，在按钮位置留下多余笔画，
		// 该短笔画还会让所属节点的底线被误判为「有内容」而错误延展。
		// 命中范围同时包含 + / 调色 / 删除(-) 三个按钮。
		// 表格的 + / - 按钮与思维导图共用同一套「按钮命中即屏蔽」策略。
		if (MindMap::IsBtnHit() || WriteTable::IsBtnHit())
		{
			// 关键：清空本帧已累积的按钮触控笔迹，防止它被提交成真实笔画
			WriteDataTemp.clear();
			RawStrokePts.clear();       // 同步丢弃正在采样的整笔，避免与后续笔画相连
			AdjustLineLine.enabled = false;

			// 同步重置书写参考点，避免按钮点击结束后与后续笔画连成一条线
			LastPoint.x = LastPoint.y = -1;
			LeafPenStartPoint.x = LeafPenStartPoint.y = -1;
			return;
		}

		if (WritePos != LastPoint || WriteDataTemp.empty())
		{
			if (WritePos.x < 1 || WritePos.y < 1) return;

			WriteData NewData;

			// 获取坐标
			if (LastPoint.x < 0 || LastPoint.y < 0)
			{
				LastPoint = WritePos;
			}

			// 坐标除以缩放，保证存入的是世界坐标
			NewData.x = LastPoint.x / scale - pd.CameraPos.x;
			NewData.y = LastPoint.y / scale - pd.CameraPos.y;
			NewData.x2 = WritePos.x / scale - pd.CameraPos.x;
			NewData.y2 = WritePos.y / scale - pd.CameraPos.y;

			if (PenW > Tool::PenSize / 2 && Tool::PenCap == 0)
			{
				PenW -= 0.6;
			}

			// 线宽按缩放比例存
			if (Tool::PenCap == 2)
			{
				if (!WriteCamera::EnableWriteCamera) NewData.w = PenW * 2;
				else NewData.w = PenW * 2 / 3;
			}
			else
			{
				if (!WriteCamera::EnableWriteCamera) NewData.w = PenW;
				else NewData.w = PenW / 3;
			}

			//柳叶笔
			if (Tool::PenCap == 3)
			{
				if (LeafPenStartPoint.x < 0 || LeafPenStartPoint.y < 0)
				{
					LeafPenStartPoint = WritePos;
				}

				NewData.StartX = LeafPenStartPoint.x / scale - pd.CameraPos.x;
				NewData.StartY = LeafPenStartPoint.y / scale - pd.CameraPos.y;
			}

			NewData.color = Tool::PenColor;
			if (Tool::PenCap == 2) NewData.w *= 1.5;
			NewData.Light = Tool::PenCap == 2;

			NewData.TempLayer = TempLayer;

			CameraManager::SleepUpdate(120);

			AdjustLineManager(WritePos);

			WriteDataTemp.push_back(NewData);
			DebugClass::PushMsg(
				L"Write " + 
				to_wstring((int)NewData.x) + L" " + to_wstring((int)NewData.y) + L" " +
				to_wstring((int)NewData.x2) + L" " + to_wstring((int)NewData.y2) + L" " +
				to_wstring((int)NewData.StartX) + L" " + to_wstring((int)NewData.StartY) + L" " +
				to_wstring((int)NewData.w));

			static int MAX_ADJUSTlINE_SHOW_BLOCK = 35 * ScreenScale;
			if (WriteDataTemp.size() > MAX_ADJUSTlINE_SHOW_BLOCK) AdjustLineLine.enabled = false;

			if (WriteTime < 30) WriteTime += 1;
		}

		ToolExpCheck(WritePos);

		LastPoint = WritePos;
	}
	// 非触控
	else
	{
		LastPoint.x = LastPoint.y = -1;
		LeafPenStartPoint.x = LeafPenStartPoint.y = -1;

		// 写字判定
		if (User::EnableWriteAdjust)
		{
			if (!WriteDataTemp.empty())
			{
				int minX = INT_MAX, maxX = INT_MIN;
				int minY = INT_MAX, maxY = INT_MIN;

				for (auto& d : WriteDataTemp)
				{
					minX = min(minX, min(d.x, d.x2));
					maxX = max(maxX, max(d.x, d.x2));
					minY = min(minY, min(d.y, d.y2));
					maxY = max(maxY, max(d.y, d.y2));
				}

				int dx = maxX - minX;
				int dy = maxY - minY;
				int maxDist = max(dx, dy);

				//  写字特征：单笔位移不大（画图/涂鸦会很大）
				static const int MAX_WRITE_DIST = WindowSize.x / 13;
				AdjustLineLine.enabled = (maxDist < MAX_WRITE_DIST);
			}
		}
		else AdjustLineLine.enabled = false;

		PenW = Tool::PenSize;

		// 清理书写缓存
		if (!WriteDataTemp.empty())
		{
			if (Debug)
			{
				static int WriteCount = 0;

				WriteCount += WriteDataTemp.size();

				if (WriteCount > 200)
				{
					WriteCount -= 200;
					FlushWriteLayer = true;
				}
			}

			auto& page = GetCurPage();
			auto& data = page.Data;

			if (data.empty())
				data.emplace_back();

			bool newRowCreated = false;
			if (data.back().size() + WriteDataTemp.size() > MAX_MEMORY_BLOCK)
			{
				data.emplace_back();
				newRowCreated = true;
			}

			page.UnDoData.push({
				static_cast<int>(data.size() - 1),
				newRowCreated ? vector<WriteData>{} : data.back()
				});

			if (User::EnableFixShape)
			{
				if (StraightenWriteDataToCircle(WriteDataTemp))
				{
					DrawNowLayer(window);
				}
				if (StraightenWriteData(WriteDataTemp))
				{
					DrawNowLayer(window);
				}
			}

			data.back().insert(
				data.back().end(),
				make_move_iterator(WriteDataTemp.begin()),
				make_move_iterator(WriteDataTemp.end())
			);

			WriteDataTemp.clear();
		}

		WriteTime = 0;
	}
}

//移动/缩放相机
void MoveCamera()
{
	static int MaxMoveSpeed = 30;

	//归位
	ResetPos.x.UpdateAnimation(XEase::EaseBasic::easeOut, 4);
	ResetPos.y.UpdateAnimation(XEase::EaseBasic::easeOut, 4);
	if (ResetPos.x.IsAnimation())
	{
		GetCurPage().CameraPos.x = ResetPos.x.value;
		FlushWriteLayer = true;
		FlushImageLayer = true;
	}
	if (ResetPos.y.IsAnimation())
	{
		GetCurPage().CameraPos.y = ResetPos.y.value;
		FlushWriteLayer = true;
		FlushImageLayer = true;
	}

	int x, y;
	Vector2i mousePos = XMsg::TouchMsg::GetTouchPos();
	x = mousePos.x;
	y = mousePos.y;

	static int TouchTime = 0;

	static int MoveSleepTime = 0;

	static Vector2i temp_mousep;

	//移动
	if ((Tool::ToolCount == 3 && (TouchNum == 1 || XMsg::KeyMsg::Keystate(VK::MouseLeft))) || (Tool::ToolCount != 2 && TouchNum >= 2 && TouchNum <= 5))
	{
		WriteStopTime = 15;
		if (MoveSleepTime == 0)
		{
			if (TouchNum == 1)
			{
				if (TouchTime < 60)TouchTime += 1;
			}

			if (temp_mousep.x != x || temp_mousep.y != y)
			{
				TouchTime = 60;
			}
			if ((TouchNum >= 2 && TouchTime > 10) || (TouchTime > 10 && TouchNum == 1) || (XMsg::KeyMsg::Keystate(VK::MouseLeft) && TouchNum == 0))
			{
				if (temp_mousep.x > 0 && temp_mousep.y > 0)
				{
					if (x - temp_mousep.x != 0 && y - temp_mousep.y != 0)
					{
						int movex = 0, movey = 0;
						movex = x - temp_mousep.x;
						movey = y - temp_mousep.y;

						static int MaxMove = 300 * ScreenScale;

						if(abs(movex) < MaxMove && abs(movey) < MaxMove)
						{
							auto& pd = GetCurPage();
							pd.CameraPos.x += movex * 100 / pd.Scale;
							pd.CameraPos.y += movey * 100 / pd.Scale;

							FlushWriteLayer = true;
							FlushImageLayer = true;
						}
					}
					temp_mousep.x = x;
					temp_mousep.y = y;
				}
				else
				{
					temp_mousep.x = x;
					temp_mousep.y = y;
				}
			}
		}
	}
	else
	{
		if (MoveSleepTime > 0) MoveSleepTime -= 1;

		temp_mousep.x = temp_mousep.y = 0;
		TouchTime = 0;
	}

	int wheel = XMsg::MouseMsg::GetMouseWheel();
	static int WheelClock = 0;

	static int StopWheelClock = 0;
	if (StopWheelClock > 0) StopWheelClock -= 1;
	//缩放
	if (Tool::ToolCount == 3 || wheel != 0)
	{
		if (TouchNum > 2) StopWheelClock = 30;
		if (wheel != 0 && TouchNum < 3 && StopWheelClock == 0)
		{
			WriteStopTime = 15;

			POINT mp = { x,y };

			int prevScale = GetCurPage().Scale;
			int delta = wheel / 100;

			if(abs(delta) < 20)
			{
				MoveSleepTime = 10;

				int AfterScale = prevScale + delta;
				if (AfterScale < 5) AfterScale = 5;
				if (AfterScale > 5000) AfterScale = 5000;

				// 只有在实际缩放发生变化时才调整位置
				if (AfterScale != prevScale)
				{
					auto& pd = GetCurPage();

					float oldScale = pd.Scale / 100.0f;
					float newScale = AfterScale / 100.0f;

					float cx = WindowSize.x / 2.0f;
					float cy = WindowSize.y / 2.0f;

					pd.CameraPos.x += (int)(cx * (1.0f / newScale - 1.0f / oldScale));
					pd.CameraPos.y += (int)(cy * (1.0f / newScale - 1.0f / oldScale));

					pd.Scale = AfterScale;

					GetCurPage().Scale = AfterScale;

					if (BottomMessage::IsMessageNow(101))
					{
						BottomMessage::UpdateCurrentMessageText(L"缩放: " + to_wstring(AfterScale) + L"%");
						BottomMessage::UpdateCurretnMessageTime(120);
					}
					else
					{
						BottomMessage::AddMessage(101, L"缩放: " + to_wstring(AfterScale) + L"%", BottomMessageType_INFO, 120);
					}

					FlushWriteLayer = true;
					FlushImageLayer = true;
				}
			}
		}
	}
}

//书写显示
int FrontAlpha = 0;
void Write::Show(RenWin& window)
{
	TouchNum = XMsg::TouchMsg::GetTouchNum();

	//初始化
	static bool DataInit = false;
	if (!DataInit)
	{
		sf::Vector2u rtSize(
			static_cast<unsigned int>(WindowSize.x),
			static_cast<unsigned int>(WindowSize.y)
		);

		WriteTempLayer = RenderTexture(rtSize);
		WriteTempLayer.setSmooth(false);

		WriteLayer = RenderTexture(rtSize); WriteLayer.setSmooth(false);
		LightLayer = RenderTexture(rtSize); LightLayer.setSmooth(false);
		ImageLayer = RenderTexture(rtSize); ImageLayer.setSmooth(false);

		WriteTempLayer.clear(Color::Transparent);
		WriteLayer.clear(Color::Transparent);
		LightLayer.clear(Color::Transparent);
		ImageLayer.clear(Color::Transparent);

		EraseStf = WindowSize.x * ScreenScale / 1400.0;

		TotalPage = 1;

		DataInit = true;
	}

	//设置更改
	if (UpdateUser > 0)
	{
		sf::Vector2u rtSize(
			static_cast<unsigned int>(WindowSize.x),
			static_cast<unsigned int>(WindowSize.y)
		);

		WriteTempLayer = RenderTexture(rtSize);

		WriteLayer = RenderTexture(rtSize);
		LightLayer = RenderTexture(rtSize);
		ImageLayer = RenderTexture(rtSize);

		WriteTempLayer.clear(Color::Transparent);
		WriteLayer.clear(Color::Transparent);
		LightLayer.clear(Color::Transparent);
		ImageLayer.clear(Color::Transparent);

		FlushWriteLayer = true;
		FlushImageLayer = true;
	}

	//绘制展台
	WriteCamera::Draw(window);

	//绘制图片
	DrawImageLayer(window);

	//绘制之前书写
	DrawLayer(window);

	//绘制当前书写
	DrawNowLayer(window);

	//绘制荧光层
	DrawLightLayer(window);

	//绘制选择
	ChooseMain(window);

	//绘制橡皮擦
	DrawEraseRect(window);

	//更新思维导图（按钮命中、节点选中、底线拓展）
	MindMap::Update();

	//处理思维导图的调色请求：点击颜色按钮后弹出色盘并写回节点颜色。
	{
		int colorReq = MindMap::TakeColorRequest();
		if (colorReq >= 0)
		{
			int ci = MindMapIndexOf(colorReq);
			if (ci >= 0)
			{
				Color picked = ChooseColorWindow(MindMapNodes[ci].color, window);
				// 改色需连带整棵子树：父项换色后子项继承同一配色，保持导图视觉统一。
				// 这里收集「自身 + 全部后代」的编号后统一写回，而非只改当前节点。
				vector<int> colorIds;
				MindMapCollectSubtree(colorReq, colorIds);
				for (int id : colorIds)
				{
					int i = MindMapIndexOf(id);
					if (i >= 0) MindMapNodes[i].color = picked;
				}
			}
		}
	}

	//绘制思维导图（底线、连接线、+ 按钮）
	MindMap::Draw(window);

	//更新表格（+ / - 按钮命中、增删行列、连带删除笔迹）
	WriteTable::Update();

	//绘制表格（底色、网格线、+ / - 按钮）
	WriteTable::Draw(window);

	//绘制对齐线
	DrawAdjustLine(window);

	if (FrontAlpha > 0)
	{
		XGraph::SetFillColor(Color(30, 30, 30, FrontAlpha));
		XGraph::RectangleShape::FillRect_WithoutBorder(0, 0, WindowSize.x, WindowSize.y, window);

		if (FrontAlpha - 9 > 0) FrontAlpha -= 9;
		else FrontAlpha = 0;
	}
}

//书写系统
void Write::WriteT(RenWin& window)
{
	MoveCamera();

	//获取擦除状态
	IsErasing = IsErase();
	if (!IsErasing)
	{
		//重置撤销栈标志
		NeedPushUnDoStack = true;

		// 擦除动作刚结束（本帧未处于擦除态）：把本次累积的擦除快照封口为一步撤销。
		// 关键修复：之前只在 DrawLayer 中累积 g_EraseBatch，却从未调用 FlushEraseBatch，
		// 导致擦除数据永远不入撤销栈——表现为「擦除后推入撤销栈不管用」。
		FlushEraseBatch(GetCurPage());
	}
	else
	{
		CameraManager::SleepUpdate(120);
	}

	WriteSub(window);
}

//新建板书
void Write::MakeNewPage()
{
	PageData.emplace_back();
	Page = PageData.size() - 1;
	TotalPage += 1;
}

//下一页/加页
void Write::NextPage()
{
	if(!WriteCamera::EnableWriteCamera)
	{
		if (Page >= TotalPage) Page = TotalPage - 1;

		if (Page == TotalPage - 1)
		{
			PageData.emplace_back();
			Page += 1;
			TotalPage += 1;
		}
		else
		{
			Page += 1;
		}

		if (BottomMessage::IsMessageNow(105))
		{
			BottomMessage::UpdateCurrentMessageText(L"第" + to_wstring(Page + 1) + L"页");
			BottomMessage::ResetY();
			BottomMessage::UpdateCurretnMessageTime(180);
		}
		else
		{
			BottomMessage::AddMessage(105, L"第" + to_wstring(Page + 1) + L"页", BottomMessageType_INFO, 180);
		}

		FrontAlpha = 255;
	}
	else
	{
		if (Page < TotalPage - 1)
		{
			Page += 1;
			FrontAlpha = 255;

			if (BottomMessage::IsMessageNow(105))
			{
				BottomMessage::UpdateCurrentMessageText(L"第" + to_wstring(Page) + L"张");
				BottomMessage::ResetY();
				BottomMessage::UpdateCurretnMessageTime(180);
			}
			else
			{
				BottomMessage::AddMessage(105, L"第" + to_wstring(Page) + L"张", BottomMessageType_INFO, 180);
			}

			Tool::UpdateCameraControl();
		}
	}

	FlushImageLayer = FlushWriteLayer = true;
	
}

//上一页
void Write::LastPage()
{
	if(!WriteCamera::EnableWriteCamera)
	{
		if (Page > 0)
		{
			Page -= 1;

			if (BottomMessage::IsMessageNow(105))
			{
				BottomMessage::UpdateCurrentMessageText(L"第" + to_wstring(Page + 1) + L"页");
				BottomMessage::ResetY();
				BottomMessage::UpdateCurretnMessageTime(180);
			}
			else
			{
				BottomMessage::AddMessage(105, L"第" + to_wstring(Page + 1) + L"页", BottomMessageType_INFO, 180);
			}
			FrontAlpha = 255;
			FlushImageLayer = FlushWriteLayer = true;
		}
		if (Page < 0) Page = 0;
	}
	else
	{
		if (Page > 1)
		{
			Page -= 1;
			FrontAlpha = 255;
			FlushImageLayer = FlushWriteLayer = true;

			if (BottomMessage::IsMessageNow(105))
			{
				BottomMessage::UpdateCurrentMessageText(L"第" + to_wstring(Page) + L"张");
				BottomMessage::ResetY();
				BottomMessage::UpdateCurretnMessageTime(180);
			}
			else
			{
				BottomMessage::AddMessage(105, L"第" + to_wstring(Page) + L"张", BottomMessageType_INFO, 180);
			}

			Tool::UpdateCameraControl();
		}
	}
}

//跳转到指定页
void Write::GoToPage(int page)
{
	if (TotalPage < 1) return;

	if (page < 0) page = 0;
	if (page > TotalPage - 1) page = TotalPage - 1;

	if (page == Page) return;

	Page = page;

	FrontAlpha = 255;
	FlushImageLayer = FlushWriteLayer = true;
}

//把内存中的图片字节解码后插入当前页（供手机上传使用，不落盘）
bool Write::AddImageFromMemory(const void* data, size_t size)
{
	if (!data || size == 0) return false;

	// 手机传来的字节流直接解码成纹理，避免产生临时文件
	IMAGE img;
	if (!img.texture.loadFromMemory(data, std::streamsize(size))) return false;

	Vector2u texSize = img.texture.getSize();
	if (texSize.x == 0 || texSize.y == 0) return false;

	img.w = int(texSize.x);
	img.h = int(texSize.y);

	PageDataS& page = GetCurPage();
	page.Images.emplace_back();

	ImageStruct& target = page.Images.back();
	target.path.clear();
	target.img = img;
	target.rote = 0;

	target.h = img.h;
	target.w = img.w;

	// 图片过大时按窗口比例缩放，保证初始可见
	if (target.h > WindowSize.y * 0.7)
	{
		target.w = img.w * WindowSize.y * 0.7 / target.h;
		target.h = WindowSize.y * 0.7;
	}
	if (target.w > WindowSize.x * 0.7)
	{
		target.h = target.h * WindowSize.x * 0.7 / target.w;
		target.w = WindowSize.x * 0.7;
	}

	// 初始位置固定在窗口中心：绘制时屏幕坐标 = pos * scale + CameraPos * scale，
	// 因此反解出 pos = 窗口中心 / scale - CameraPos。
	float scale = page.Scale / 100.0f;
	if (scale <= 0) scale = 1.0f;

	target.pos.x = (int)(WindowSize.x / 2 / scale) - page.CameraPos.x;
	target.pos.y = (int)(WindowSize.y / 2 / scale) - page.CameraPos.y;

	FlushImageLayer = true;

	return true;
}

//渲染指定页缩略图到纹理（不改变当前页）
void Write::GetPageThumbnail(int pageIndex, RenderTexture& rt)
{
	if (pageIndex < 0 || pageIndex >= (int)PageData.size()) return;

	//保存当前页
	int oldPage = Page;

	auto& pd = PageData[pageIndex];

	rt.clear(Color(30, 30, 30));

	float scale = pd.Scale / 100.0f;
	if (scale <= 0) scale = 1.0f;

	float camScaleX = pd.CameraPos.x * scale;
	float camScaleY = pd.CameraPos.y * scale;

	//绘制该页所有笔画
	for (int i = 0; i < (int)pd.Data.size(); ++i)
	{
		for (int k = 0; k < (int)pd.Data[i].size(); ++k)
		{
			auto& data = pd.Data[i][k];

			float sx1 = data.x * scale + camScaleX;
			float sy1 = data.y * scale + camScaleY;
			float sx2 = data.x2 * scale + camScaleX;
			float sy2 = data.y2 * scale + camScaleY;

			XGraph::LineShape::SetLineWidth(data.w * scale);
			if (data.StartX < 0 && data.StartY < 0)
			{
				XGraph::SetColor(data.color);
				XGraph::LineShape::Line(sx1, sy1, sx2, sy2, rt);
			}
			else
			{
				float ssx1 = data.StartX * scale + camScaleX;
				float ssy1 = data.StartY * scale + camScaleY;
				DrawFilledPolygon({ {(int)ssx1,(int)ssy1},{(int)sx1,(int)sy1},{(int)sx2,(int)sy2} }, data.color, rt);
			}
		}
	}

	rt.display();

	//恢复当前页（本函数不修改 Page，仅作保险）
	Page = oldPage;
}

//撤销
void Write::UnDo()
{
	auto& page = GetCurPage();
	auto& undoStack = page.UnDoData;
	auto& data = page.Data;

	if (undoStack.empty())
		return;

	auto node = move(undoStack.top());
	undoStack.pop();

	// 整页快照撤销（清屏）：直接把整页 Data 回填为清屏前的完整内容。
	// 必须在「索引校验」之前处理，因为清屏会重建 Data（只剩一行空行），
	// 旧的 Index 已无意义。
	if (!node.PageSnapshot.empty())
	{
		data = move(node.PageSnapshot);
		FlushWriteLayer = true;
		return;
	}

	// 批量擦除撤销：一次擦除动作（按下到抬起）可能擦掉多行、多条笔画，
	// 这里按快照逐行整体回填，从而「一次擦除 = 一步撤销」。
	// 必须在「索引校验」之前处理，因为批量擦除的 Index 恒为 -1，不参与单行定位。
	if (!node.EraseSnapshot.empty())
	{
		for (auto& item : node.EraseSnapshot)
		{
			const int row = item.first;
			// 防御：行下标可能因期间的其他结构性改动而失效
			if (row < 0 || row >= static_cast<int>(data.size())) continue;

			// 注意：擦除只从行内删元素，不会删行，故行下标在本次擦除期间保持稳定；
			// 这里用「擦除前的整行内容」覆盖回该行即可完整还原。
			data[row] = move(item.second);
		}
		FlushWriteLayer = true;
		return;
	}

	// 防御：索引非法
	if (node.Index < 0 || node.Index >= static_cast<int>(data.size()))
		return;

	// 新增行导致的撤销
	if (node.UnDoData.empty())
	{
		data.erase(data.begin() + node.Index);
	}
	// 修改行导致的撤销
	else
	{
		data[node.Index] = move(node.UnDoData);
	}

	FlushWriteLayer = true;
}

//擦除全部
void Write::EraseAll()
{
	// 推入撤销栈：清屏是一次「整页」级别的修改，必须保存整页快照。
	// 旧实现只保存 Data.back()，页面存在多行（超过 MAX_MEMORY_BLOCK 自动分块）时，
	// 撤销只能恢复最后一行，其余行永久丢失。改用 PageSnapshot 保存全部行的擦除前内容。
	{
		auto& page = GetCurPage();

		// 判断整页是否存在有效内容：任一非空行即视为有内容
		bool hasContent = false;
		for (const auto& row : page.Data)
		{
			if (!row.empty()) { hasContent = true; break; }
		}

		if (hasContent)
		{
			UnDoStack node;
			node.Index = static_cast<int>(page.Data.size() - 1);	// 兼容旧字段，整页撤销时不使用
			node.UnDoData.clear();									// 置空：标记为整页快照分支
			node.PageSnapshot = page.Data;							// 擦除前的整页内容拷贝

			page.UnDoData.push(move(node));
		}
	}

	GetCurPage().Data.clear();

	GetCurPage().Data.emplace_back();

	// 清屏同步清除思维导图：重置为未激活状态，
	// 避免清屏后仍残留思维导图（与"清屏"语义保持一致）。
	MindMap::Clear();

	// 表格同理：清屏后不应残留空表格的白色底纹与网格线
	WriteTable::Clear();

	FlushWriteLayer = true;
}

//启用/禁用 草稿层
void Write::EnableTempLayer(bool enable)
{
	TempLayer = enable;

	wstring text = enable ? L"打开" : L"关闭";
	text += L"草稿层";

	if (BottomMessage::IsMessageNow(103))
	{
		BottomMessage::UpdateCurrentMessageText(text);
		BottomMessage::UpdateCurretnMessageTime(180);
		BottomMessage::ResetY();
	}
	else
	{
		BottomMessage::AddMessage(103, text, BottomMessageType_INFO, 180);
	}
}

//上/下 滑行
void Write::UpScrollPage()
{
	static int Speed = WindowSize.y / 4;
	ResetPos.y.SetAnimation(ResetPos.y.value + Speed);
}
void Write::DownScrollPage()
{
	static int Speed = -WindowSize.y / 4;
	ResetPos.y.SetAnimation(ResetPos.y.value + Speed);
}

void Write::ResetMove()
{
	ResetPos.x.SetAnimationStartValue(GetCurPage().CameraPos.x);
	ResetPos.y.SetAnimationStartValue(GetCurPage().CameraPos.y);
	ResetPos.x.SetAnimation(0, 120);
	ResetPos.y.SetAnimation(0, 120);
}

//图片管理
#pragma region MyRegion

bool ImageManager::AddImage(wstring path,RenWin& window)
{
	Tool::SetMainToolCount(2);
	
	GetCurPage().Images.emplace_back();
	if (!XImage::NewImage(GetCurPage().Images.back().img, path))
	{
		return false;
	}
	else
	{
		ImageStruct& img = GetCurPage().Images.back();

		SkipImageIndex = -1;

		// 尺寸先取解码后的原始像素尺寸
		img.h = img.img.h, img.w = img.img.w;

		const auto& pd = GetCurPage();
		const float scale = pd.Scale > 0 ? pd.Scale / 100.0f : 1.0f;

		// 初始尺寸要求：整张图完整落在窗口内，并且四周留出窗口 0.2 比例的空隙，
		// 即图片实际占用不超过窗口的 80%（两侧各留 10%）。
		// 关键：w/h 是世界尺寸，而「窗口空隙」是视口尺寸，必须先把窗口可用区域
		// 除以 scale 换算到世界空间再比较，否则页面缩放不是 100% 时照样会溢出屏幕。
		const float kViewRatio = 0.8f;
		const float maxWorldW = WindowSize.x * kViewRatio / scale;
		const float maxWorldH = WindowSize.y * kViewRatio / scale;

		if (img.w > 0 && img.h > 0 && maxWorldW > 0.0f && maxWorldH > 0.0f)
		{
			// 两个方向各算一个适配比例，取较小者：保证等比缩放且两个方向都不越界
			const float fitX = maxWorldW / static_cast<float>(img.w);
			const float fitY = maxWorldH / static_cast<float>(img.h);
			const float fit = min(fitX, fitY);

			// 只缩小不放大：小图保持原始像素尺寸，避免被拉伸发糊
			if (fit < 1.0f)
			{
				img.w = max(1, static_cast<int>(lround(img.w * static_cast<double>(fit))));
				img.h = max(1, static_cast<int>(lround(img.h * static_cast<double>(fit))));
			}
		}

		// 新图一开始就按「世界坐标中心点」居中放到当前视口中央。
		// pos 存的是图片中心的世界坐标，必须先把视口中心换算回世界空间，
		// 否则 CameraPos/Scale 不为默认值时图片会偏出可视区域。
		img.pos.x = static_cast<int>(lround(WindowSize.x / 2.0 / scale - pd.CameraPos.x));
		img.pos.y = static_cast<int>(lround(WindowSize.y / 2.0 / scale - pd.CameraPos.y));

		// 直接切换为「选中该图片」
		SetChooseImage(GetCurPage().Images.size() - 1);

		FlushImageLayer = true;
		FlushWriteLayer = true;

		XMsg::ClearMsg();
		XMsg::SetSleepTime(10);
		return true;
	}
}

// 让相机居中聚焦到世界坐标 target
Vector2i FocusCameraOn(Vector2i target)
{
	auto& pd = GetCurPage();
	float scale = pd.Scale / 100.0f;
	if (scale <= 0) scale = 1.0f;

	Vector2i result;
	result.x = (int)((WindowSize.x / 2.0f) / scale - target.x);
	result.y = (int)((WindowSize.y / 2.0f) / scale - target.y);

	pd.CameraPos = result;
	return result;
}

//缩放
Vector2i ClampVector2i(int x, int y, int MaxX, int MaxY, bool Lock)
{
	// 先钳制到 [0, Max]
	int cx = max(0, min(x, MaxX));
	int cy = max(0, min(y, MaxY));

	if (Lock && (cx != 0 || cy != 0))
	{
		// 保持原始比例，用较小的缩放系数
		double scaleX = (MaxX > 0) ? static_cast<double>(cx) / MaxX : 0.0;
		double scaleY = (MaxY > 0) ? static_cast<double>(cy) / MaxY : 0.0;
		double scale = max(scaleX, scaleY); // 取较大需求 -> 缩小

		if (scale > 1.0)
		{
			cx = static_cast<int>(cx / scale);
			cy = static_cast<int>(cy / scale);
		}
	}

	return { cx, cy };
}

#pragma endregion

//文件管理
#pragma region MyRegion

// 导出目标长边像素：始终输出 4K（3840）级别画布，短边按内容比例自适应。
// 说明：画布尺寸不再绑定「窗口大小 × 固定倍率」，而是由内容包围盒反推缩放，
// 因此无论内容多大多小都能完整导出，且移动过的笔迹不会被裁切。
static const float EXPORT_LONG_SIDE = 3840.0f;

// 导出画布边缘留白（逻辑像素），乘以 ScreenScale 后换算到实际像素
static const float EXPORT_PADDING = 60.0f;

// 4K 画布下的叠加渲染倍率：以 1.35 倍超采样后再线性降采样，
// 用「先放大后缩小」的方式平滑边缘，显著削弱 SDF 在 4K 下的残留锯齿；
// 相比直接对裸露笔迹做 4x 超采样，显存与耗时更可控，兼顾性能。
static const float EXPORT_AA_SUPERSAMPLE = 1.35f;

//辅助函数
#pragma region MyRegion

// ===== 思维导图导出绘制（无按钮，底线延展替代） =====
static void MindMapDrawToExport(RenderTarget& rt, float scale, float camX, float camY,
	float offsetX, float offsetY)
{
	if (!MindMapActived || MindMapNodes.empty()) return;

	// 世界坐标 -> 导出画布坐标
	// 调用方保证 camX = camY = 0，offsetX = offsetY = pad
	auto EX = [&](int x) { return (float)(x * scale + camX + offsetX); };
	auto EY = [&](int y) { return (float)(y * scale + camY + offsetY); };

	int gap = MindMapLineGap();
	int lw = max(1, (int)(max(2, WindowSize.y / 260) * scale));

	// ① 父子连接线：从「延展底线末端」出发
	XGraph::LineShape::SetLineWidth((float)lw);
	for (auto& n : MindMapNodes)
	{
		float extendedLineW = n.lineEase.value + (float)MindMapBtnZoneW();
		float px = EX(n.x + (int)extendedLineW);
		float py = EY(n.y + n.lineH + gap);

		for (int c : n.children)
		{
			int ci = MindMapIndexOf(c);
			if (ci < 0) continue;

			auto& child = MindMapNodes[ci];
			float cx = EX(child.x);
			float cy = EY(child.y + child.lineH + gap);

			Color lc = n.color;
			lc.a = 255;
			XGraph::SetColor(lc);

			int detachC = max(1, (int)(MindMapLinkDetach() * scale));

			bool straightLine = (n.children.size() == 1) ||
				(abs((int)(cy - py)) <= max(2, (int)(4 * scale)));

			if (straightLine)
			{
				XGraph::LineShape::Line(px, py, cx, (float)(cy - detachC), rt);
				continue;
			}

			float hSpan = (float)abs((int)(cx - px));
			float ctrl = hSpan * 0.55f;
			if (ctrl < 1.0f) ctrl = 1.0f;

			float y3 = cy - detachC;
			float c1x = px + ctrl, c1y = py + (y3 - py) * 0.2f;
			float c2x = cx - ctrl, c2y = y3 - (y3 - py) * 0.2f;

			auto CubicAt = [](float p0, float p1, float p2, float p3, float t)
				{
					float mt = 1.0f - t;
					return mt * mt * mt * p0
						+ 3.0f * mt * mt * t * p1
						+ 3.0f * mt * t * t * p2
						+ t * t * t * p3;
				};

			// 4K 下曲线分段过少会产生可见折角，这里按实际像素长度自适应细分
			const int SEG = max(32, (int)(hSpan / 12.0f));
			float lastX = px, lastY = py;
			for (int s = 1; s <= SEG; ++s)
			{
				float t = (float)s / SEG;
				float nx = CubicAt(px, c1x, c2x, cx, t);
				float ny = CubicAt(py, c1y, c2y, y3, t);
				XGraph::LineShape::Line(lastX, lastY, nx, ny, rt);
				lastX = nx; lastY = ny;
			}
		}
	}

	// ② 节点底线：延展到按钮区右缘，不画任何按钮
	for (auto& n : MindMapNodes)
	{
		float extendedLineW = n.lineEase.value + (float)MindMapBtnZoneW();
		float lineY = EY(n.y + n.lineH + gap);
		float x1 = EX(n.x);
		float x2 = EX(n.x + (int)extendedLineW);

		XGraph::SetColor(n.color);
		XGraph::LineShape::SetLineWidth((float)lw);
		XGraph::LineShape::Line(x1, lineY, x2, lineY, rt);
	}
}

// 计算某一页内容在世界坐标下的包围盒；返回 false 表示该页无任何内容
// minX/minY/maxX/maxY 为输出参数，单位为世界坐标
// includeMindMap / includeTable：思维导图与表格都是「全局的单份数据」，
// 只属于当前正在编辑的那一页，因此必须由调用方显式声明本页是否把二者算进来，
// 否则同一份表格/导图会被算进每一页的包围盒，导致其它页画出大片空白区域。
static bool ComputePageBounds(const PageDataS& pd, bool includeMindMap, bool includeTable,
	float& minX, float& minY, float& maxX, float& maxY)
{
	minX = FLT_MAX; minY = FLT_MAX;
	maxX = -FLT_MAX; maxY = -FLT_MAX;

	// 笔迹：按线宽外扩，避免边缘被切掉
	auto expandByStroke = [&](float x, float y, float x2, float y2, float w)
		{
			float halfW = max(w, 1.f) * 1.5f;
			minX = min(minX, min(x, x2) - halfW);
			maxX = max(maxX, max(x, x2) + halfW);
			minY = min(minY, min(y, y2) - halfW);
			maxY = max(maxY, max(y, y2) + halfW);
		};

	for (size_t i = 0; i < pd.Data.size(); ++i)
	{
		for (size_t k = 0; k < pd.Data[i].size(); ++k)
		{
			const WriteData& data = pd.Data[i][k];
			expandByStroke(data.x, data.y, data.x2, data.y2, data.w);
			// 三角填充笔迹的第三个顶点同样要纳入包围盒
			if (!(data.StartX < 0 && data.StartY < 0))
				expandByStroke(data.StartX, data.StartY, data.StartX, data.StartY, data.w);
		}
	}

	// 图片/表格截图层：图片以 pos 为中心绘制（旋转以中心为轴），
	// 旋转任意角度后最远点距中心为对角线半径，因此按对角线外扩可覆盖所有旋转角。
	// 表格的单元格内容虽然单独记录在 TableNodes 中，但渲染时同样以图片形式贴出，
	// 这里一并纳入包围盒，避免表格被裁切。
	for (size_t i = 0; i < pd.Images.size(); i++)
	{
		const ImageStruct& img = pd.Images[i];
		if (img.w <= 0 || img.h <= 0) continue;
		float diag = (float)hypot((double)img.w, (double)img.h) * 0.5f;
		minX = min(minX, img.pos.x - diag);
		maxX = max(maxX, img.pos.x + diag);
		minY = min(minY, img.pos.y - diag);
		maxY = max(maxY, img.pos.y + diag);
	}

	// 表格层：表格不是图片，它是按 TableNode 的行列尺寸实时绘制出来的网格线，
	// 因此必须在这里按 左上角 + 各行列累计尺寸 精确外扩（不能依赖 pd.Images，
	// 表格根本没有截图进 Images）。同时还要把 + / - 操作按钮的外沿一并算进去，
	// 因为这些按钮确实会被绘制出来（见 WriteTable::Draw），漏算就会被裁掉。
	// 注意：网格线有宽度，单元格文字也可能贴近边界，所以统一再加一道线宽余量。
	if (includeTable && TableActived && !TableNodes.empty())
	{
		// 与 WriteTable::Draw 完全相同的线宽口径，保证包围盒与绘制结果对齐
		float lwHalf = (float)max(2, WindowSize.y / 260) * 0.5f;
		// 按钮视觉半径（世界坐标），按钮圆心可能落在表格外沿之外
		float btnR = (float)TableBtnR() + 1.0f;
		// 边框/文字溢出余量：按默认行高的一小部分估算
		float padT = max(2.0f, (float)TableRowH() * 0.12f) + lwHalf;

		for (size_t i = 0; i < TableNodes.size(); ++i)
		{
			// 必须是可写引用：TableRight / TableBottom / Table*BtnPos 内部都会
			// 调用 TableEnsureSize 修正未补齐的 RowHeights/ColWidths，
			// 用 const 引用会直接编译失败（C2664）。
			TableNode& t = TableNodes[i];
			if (t.Rows <= 0 || t.Cols <= 0) continue;

			// TableRight / TableBottom 内部已按行列累计真实尺寸求和，
			// 直接复用可避免包围盒与绘制各写一套累加逻辑而产生偏差。
			float right = (float)TableRight(t);
			float bottom = (float)TableBottom(t);

			float l = (float)t.X - padT;
			float tp = (float)t.Y - padT;
			float r = right + padT;
			float b = bottom + padT;

			// 三个操作按钮（加列、加行、删除）圆心均在表格外侧或表头格内，
			// 逐个并入包围盒，保证按钮圆完整可见
			Vector2i btnPos[3] = {
				TableAddColBtnPos(t),   // + 加列
				TableAddRowBtnPos(t),   // + 加行
				TableDelBtnPos(t, 0, 0) // 左上角删除按钮（所有表格都存在）
			};
			for (int bi = 0; bi < 3; ++bi)
			{
				l = min(l, (float)btnPos[bi].x - btnR);
				r = max(r, (float)btnPos[bi].x + btnR);
				tp = min(tp, (float)btnPos[bi].y - btnR);
				b = max(b, (float)btnPos[bi].y + btnR);
			}

			minX = min(minX, l);
			maxX = max(maxX, r);
			minY = min(minY, tp);
			maxY = max(maxY, b);
		}
	}

	// 思维导图层：节点除了正文区域，还会绘制
	// ① 节点底线（向右延展 lineEase + 按钮区宽度）
	// ② 父子连接曲线（从父节点延展底线末端，向下连到子节点上方 kDetach 处）
	// 因此包围盒必须同时覆盖「延展底线右端」和「向下延伸的连线高度」，
	// 否则最后一个子节点下方的连线、以及最右节点的延展底线会被裁掉。
	if (includeMindMap && MindMapActived && !MindMapNodes.empty())
	{
		int mmGap = MindMapLineGap();
		// 连线从父节点底线下方 gap 处再向下延伸约 detach 距离才接上子节点，
		// 底边额外补 gap + detach，保证连线最低点落在画布内。
		float linkBottom = (float)(mmGap + MindMapLinkDetach());
		// 连接线自身有线宽，按线宽的一半再外扩，避免最外侧连线被切边
		float linkHalfW = max(1.0f, (float)max(2, WindowSize.y / 260) * 0.5f);

		for (auto& n : MindMapNodes)
		{
			// 文本区左边界：文字从 n.x 起绘制，但节点可能有缩进/项目符号，
			// 左侧按半个行高外扩，防止首字符被切。
			float l = (float)n.x - (float)n.lineH * 0.25f;
			// 右侧：延展底线终点（lineEase + 按钮区宽度）即最右绘制位置
			float r = (float)(n.x + (int)n.lineEase.value + MindMapBtnZoneW());
			// 顶部：文字纵向以 n.y 为行首，向上留半个行高覆盖字形上伸部分
			float t = (float)n.y - (float)n.lineH * 0.5f;
			// 底部：节点底线在 n.y + lineH + gap，连线再向下延伸 linkBottom
			float b = (float)(n.y + n.lineH + mmGap) + linkBottom;

			minX = min(minX, l - linkHalfW);
			maxX = max(maxX, r + linkHalfW);
			minY = min(minY, t - linkHalfW);
			maxY = max(maxY, b + linkHalfW);
		}
	}

	return (minX <= maxX && minY <= maxY);
}

// 单页导出布局描述：由内容包围盒反推的画布尺寸与缩放关系
struct ExportLayout
{
	unsigned int canvasW = 0;		// 最终输出像素宽
	unsigned int canvasH = 0;		// 最终输出像素高
	unsigned int ssW = 0;			// 超采样渲染纹理宽
	unsigned int ssH = 0;			// 超采样渲染纹理高
	float scale = 1.0f;				// 世界坐标 -> 最终像素的缩放系数
	float ssScale = 1.0f;			// 世界坐标 -> 超采样纹理的缩放系数
	float pad = 0.0f;				// 最终画布上的边距（像素）
	float ssPad = 0.0f;				// 超采样画布上的边距（像素）
	float originX = 0.0f;			// 世界坐标原点在最终画布上的 X（像素）
	float originY = 0.0f;			// 世界坐标原点在最终画布上的 Y（像素）
};

// 依据内容包围盒计算导出布局：长边固定 4K，短边按比例，四周保留空隙
// pageScale：页面自身缩放系数（Write::Scale / 100），内容会按此比例放大/缩小，
// 必须一并纳入画布尺寸计算，否则放大后的内容会超出画布被裁掉。
static ExportLayout ComputeExportLayout(const PageDataS& pd, bool includeMindMap, bool includeTable, float pageScale)
{
	ExportLayout out;

	float minX = 0.f, minY = 0.f, maxX = 0.f, maxY = 0.f;
	bool hasContent = ComputePageBounds(pd, includeMindMap, includeTable, minX, minY, maxX, maxY);
	if (!hasContent)
	{
		// 无内容时退化为整屏范围，保证仍能输出一张空白 4K 图
		minX = minY = 0.f;
		maxX = WindowSize.x;
		maxY = WindowSize.y;
	}

	// 内容包围盒尺寸（世界坐标）；页面缩放后实际占用空间同步放大
	float contentW = max(1.0f, maxX - minX) * pageScale;
	float contentH = max(1.0f, maxY - minY) * pageScale;

	// 边距：按 DPI 缩放，保证 4K 下仍有明显空隙
	float padWorld = EXPORT_PADDING * ScreenScale;

	// 内容 + 双边距决定长边，长边固定 EXPORT_LONG_SIDE
	float paddedW = contentW + padWorld * 2.0f;
	float paddedH = contentH + padWorld * 2.0f;
	float longSide = max(paddedW, paddedH);
	float scale = EXPORT_LONG_SIDE / longSide;

	// 浮点乘加在极端比例下会丢 1 像素，向上取整避免边缘被裁掉
	unsigned int canvasW = (unsigned int)ceilf(paddedW * scale);
	unsigned int canvasH = (unsigned int)ceilf(paddedH * scale);

	// RenderTexture 尺寸上限保护，防止超宽画布创建失败
	const unsigned int MAX_DIM = 16384;
	if (canvasW > MAX_DIM || canvasH > MAX_DIM)
	{
		float shrink = min((float)MAX_DIM / canvasW, (float)MAX_DIM / canvasH);
		scale *= shrink;
		canvasW = (unsigned int)ceilf(paddedW * scale);
		canvasH = (unsigned int)ceilf(paddedH * scale);
	}

	out.canvasW = max(1u, canvasW);
	out.canvasH = max(1u, canvasH);
	out.scale = scale;
	out.pad = padWorld * scale;

	// 超采样纹理：与最终画布保持同一比例，从而让边距在两级画布上等价
	out.ssScale = scale * EXPORT_AA_SUPERSAMPLE;
	out.ssW = max(1u, (unsigned int)ceilf(paddedW * out.ssScale));
	out.ssH = max(1u, (unsigned int)ceilf(paddedH * out.ssScale));
	out.ssPad = padWorld * out.ssScale;

	// 世界坐标原点 → 画布像素：先平移 minX/minY 再缩放并加边距
	out.originX = (0.0f - minX) * scale + out.pad;
	out.originY = (0.0f - minY) * scale + out.pad;
	return out;
}

// 把指定板书页完整渲染到最终输出纹理（尺寸由内容包围盒反推，长边 4K）
// drawTable 为 true 时把表格（网格线 + 操作按钮）一并绘制出来。
// 表格与思维导图一样是全局单份数据，只归属当前页，故由此开关显式控制。
// 返回 false 表示纹理创建失败
static bool RenderPageToTexture(const PageDataS& pd, bool drawMindMap, bool drawTable, Texture& outTex)
{
	// 页面自身缩放（用户缩放板书内容时生效）；必须与布局共用同一系数，
	// 否则画布按未缩放内容开尺寸，放大后的笔迹会溢出画布被裁掉（保存不全）。
	float pageScale = pd.Scale / 100.0f;
	if (pageScale <= 0) pageScale = 1.0f;

	// 先依据内容计算布局（长边固定 4K，四周留白，短边自适应）
	// 注意：把 pageScale 一并传入，使画布尺寸按「缩放后的实际占用」计算
	ExportLayout layout = ComputeExportLayout(pd, drawMindMap, drawTable, pageScale);

	float eScale = layout.ssScale * pageScale;
	float ePadX = layout.ssPad;	// 超采样画布上与最终画布等价的世界边距
	float ePadY = layout.ssPad;

	// 世界坐标 -> 超采样画布坐标；先按包围盒左下角对齐（-minX/-minY），
	// 再加边距，保证所有内容（含移动过的笔迹）完整落在画布内
	float minX = 0.f, minY = 0.f, maxX = 0.f, maxY = 0.f;
	if (!ComputePageBounds(pd, drawMindMap, drawTable, minX, minY, maxX, maxY))
	{
		minX = minY = 0.f;
		maxX = WindowSize.x;
		maxY = WindowSize.y;
	}
	auto W2E_X = [&](float x) { return (x - minX) * eScale + ePadX; };
	auto W2E_Y = [&](float y) { return (y - minY) * eScale + ePadY; };

	// 超采样纹理：以高于最终画布的分辨率渲染，最后整体降采样获得平滑边缘
	RenderTexture rt(sf::Vector2u(layout.ssW, layout.ssH));
	if (!rt.isSmooth())
		rt.setSmooth(true);
	rt.clear(Color(30, 30, 30));

	// 图片层：注意旋转图片时按对角线预留，避免旋转后超出包围盒
	for (size_t i = 0; i < pd.Images.size(); i++)
	{
		const ImageStruct& img = pd.Images[i];
		float sw = img.w * eScale;
		float sh = img.h * eScale;
		if (sw <= 0 || sh <= 0 || img.img.w <= 0 || img.img.h <= 0) continue;
		float ScaleX = sw / (float)img.img.w;
		float ScaleY = sh / (float)img.img.h;
		XImage::PutRoteScaleImage(
			const_cast<IMAGE&>(img.img), W2E_X(img.pos.x), W2E_Y(img.pos.y), (float)img.rote,
			ScaleX, ScaleY, rt, 0.5, 0.5);
	}

	// 笔画层：线宽同步放大，避免超采样时线条变细
	for (size_t i = 0; i < pd.Data.size(); ++i)
	{
		for (size_t k = 0; k < pd.Data[i].size(); ++k)
		{
			const WriteData& data = pd.Data[i][k];
			float sx1 = W2E_X(data.x);
			float sy1 = W2E_Y(data.y);
			float sx2 = W2E_X(data.x2);
			float sy2 = W2E_Y(data.y2);

			XGraph::LineShape::SetLineWidth(data.w * eScale);
			if (data.StartX < 0 && data.StartY < 0)
			{
				XGraph::SetColor(data.color);
				XGraph::LineShape::Line(sx1, sy1, sx2, sy2, rt);
			}
			else
			{
				float ssx1 = W2E_X(data.StartX);
				float ssy1 = W2E_Y(data.StartY);
				DrawFilledPolygon({ {(int)ssx1,(int)ssy1},{(int)sx1,(int)sy1},{(int)sx2,(int)sy2} }, data.color, rt);
			}
		}
	}

	// 叠加思维导图（同样使用超采样坐标，边缘留白与内容一致）
	if (drawMindMap)
		MindMapDrawToExport(rt, eScale, -minX, -minY, ePadX, ePadY);

	// 叠加表格：表格不是图片，必须在这里按导出坐标重新绘制网格线与操作按钮。
	// 绘制口径与 WriteTable::Draw 完全一致（同样的行列累加、同样的线宽），
	// 只是把「世界坐标 -> 屏幕坐标」的映射换成「世界坐标 -> 超采样画布坐标」。
	if (drawTable && TableActived && !TableNodes.empty())
	{
		// 线宽按 eScale 放大，保证超采样与最终降采样后视觉线宽与屏幕一致
		float lw = max(1.0f, (float)max(2, WindowSize.y / 260) * eScale);
		float btnR = (float)TableBtnR() * eScale;       // 按钮半径同步缩放
		float arm = max(1.0f, btnR * 0.5f);             // 按钮内「+ / -」笔画半长
		float btnLw = max(1.0f, lw);                    // 按钮内笔画线宽

		for (size_t ti = 0; ti < TableNodes.size(); ++ti)
		{
			// 绘制过程会调用 TableEnsureSize 修正行列数组，故需非 const 引用
			TableNode& t = TableNodes[ti];
			if (t.Rows <= 0 || t.Cols <= 0) continue;

			// 网格线：与屏幕绘制同样先横后竖，颜色保持浅灰
			XGraph::SetColor(Color(180, 180, 180));
			XGraph::LineShape::SetLineWidth(lw);

			// 横线：逐行累加前缀坐标（行高可被书写内容撑大，不能等距）
			int lineY = t.Y;
			for (int row = 0; row <= t.Rows; ++row)
			{
				float y = W2E_Y((float)lineY);
				XGraph::LineShape::Line(W2E_X((float)t.X), y, W2E_X((float)TableRight(t)), y, rt);
				lineY += TableRowSize(t, row);
			}

			// 竖线：同理逐列累加前缀坐标
			int lineX = t.X;
			for (int col = 0; col <= t.Cols; ++col)
			{
				float x = W2E_X((float)lineX);
				XGraph::LineShape::Line(x, W2E_Y((float)t.Y), x, W2E_Y((float)TableBottom(t)), rt);
				lineX += TableColSize(t, col);
			}

			// 操作按钮：导出的是「成品图」，按钮属于编辑期控件，不应出现在保存结果里，
			// 因此这里只画表格网格，不画 + / - 按钮（包围盒已为它们预留空间，
			// 多出的空白只会让边距略宽，不会裁切任何内容）。
			(void)btnR; (void)arm; (void)btnLw;
		}
	}

	rt.display();

	// 降采样：把超采样纹理缩放到最终像素尺寸，消除残余锯齿
	RenderTexture finalRt(sf::Vector2u(layout.canvasW, layout.canvasH));
	finalRt.clear(Color(30, 30, 30));
	{
		// 使用平滑采样保证缩放插值，杜绝二次锯齿
		Texture& srcTex = const_cast<Texture&>(rt.getTexture());
		srcTex.setSmooth(true);
		Sprite sp(srcTex);
		float sx = (float)layout.canvasW / (float)layout.ssW;
		float sy = (float)layout.canvasH / (float)layout.ssH;
		sp.setScale(sf::Vector2f(sx, sy));
		finalRt.draw(sp);
	}
	finalRt.display();

	outTex = finalRt.getTexture();
	return true;
}

// 待导出的单页描述：把页面数据与「该页是否绘制思维导图 / 表格」绑定在一起，
// 避免渲染阶段再去猜测二者的归属，导致内容被漏画或误画。
// 思维导图与表格都是全局单份数据，只属于当前正在编辑的那一页。
struct ExportPage
{
	const PageDataS* pd = nullptr;	// 页面数据（普通页或展台页）
	bool drawMindMap = false;		// 本页是否需要叠加思维导图
	bool drawTable = false;			// 本页是否需要叠加表格网格
};

// 判断某页是否含有可导出的图片内容。
// 注意：表格不在此判定范围内——表格是 TableNodes 实时绘制的网格，
// 并不会写进 Images；它的存在性由调用方通过 ExportPage::drawTable 显式声明。
// 这里以「带有效纹理且尺寸为正」作为有效图片的判定依据，
// 用于排除用户删除图片后残留的空壳项。
static bool PageHasDrawableImage(const PageDataS& pd)
{
	for (size_t i = 0; i < pd.Images.size(); ++i)
	{
		const ImageStruct& img = pd.Images[i];
		if (img.w > 0 && img.h > 0 && img.img.w > 0 && img.img.h > 0)
			return true;
	}
	return false;
}

// 判断某页是否存在可导出的笔迹
static bool PageHasStroke(const PageDataS& pd)
{
	for (size_t i = 0; i < pd.Data.size(); ++i)
	{
		if (!pd.Data[i].empty()) return true;
	}
	return false;
}

// 把当前所有有内容的板书页导出为图片文件（图片、表格、思维导图、笔迹一并导出）
// dir: 输出目录；ext: 文件扩展名（png 等）
// 返回值：成功写出的图片数量，0 表示没有任何页面可导出或全部写出失败
static int SaveAsImage(const wstring& dir, const wstring& ext)
{
	// 思维导图只有一份全局数据，它始终跟随「当前正在编辑的那一页」：
	// 因此只有当前页才允许叠加思维导图，其余页导出纯图片/表格/笔迹，
	// 否则同一份导图会被重复画到每一页上。
	const bool mindMapVisible = MindMapActived && !MindMapNodes.empty();
	// 表格同理：TableNodes 也是全局单份数据，只属于当前页。
	const bool tableVisible = TableActived && !TableNodes.empty();

	vector<ExportPage> pages;

	// ① 普通板书页：仅在非展台模式下，Write::Page 指向的是普通页
	for (size_t i = 0; i < PageData.size(); ++i)
	{
		const PageDataS& pd = PageData[i];
		bool isCurrent = (!WriteCamera::EnableWriteCamera && (int)i == Write::Page);
		bool hasMindMap = mindMapVisible && isCurrent;
		bool hasTable = tableVisible && isCurrent;

		// 图片、笔迹、思维导图、表格任意一类存在即可导出该页
		// （表格是实时绘制的网格，不体现在 pd.Images 里，必须单独判断）
		if (!PageHasDrawableImage(pd) && !PageHasStroke(pd) && !hasMindMap && !hasTable)
			continue;

		pages.push_back(ExportPage{ &pd, hasMindMap, hasTable });
	}

	// ② 展台专用页：仅在展台模式下，Write::Page 指向的是展台页
	for (size_t i = 0; i < CameraPageData.size(); ++i)
	{
		const PageDataS& pd = CameraPageData[i];
		bool isCurrent = (WriteCamera::EnableWriteCamera && (int)i == Write::Page);
		bool hasMindMap = mindMapVisible && isCurrent;
		bool hasTable = tableVisible && isCurrent;

		if (!PageHasDrawableImage(pd) && !PageHasStroke(pd) && !hasMindMap && !hasTable)
			continue;

		pages.push_back(ExportPage{ &pd, hasMindMap, hasTable });
	}

	// 页面上什么都没画时直接返回 0，让调用方弹出「导出失败」，
	// 而不是生成一堆全黑空白图伪装成成功。
	if (pages.empty()) return 0;

	int saved = 0;
	for (size_t i = 0; i < pages.size(); ++i)
	{
		const PageDataS* pd = pages[i].pd;
		if (!pd) continue;

		// 纹理在渲染函数内部按内容尺寸创建，尺寸不再绑定窗口大小
		Texture tex;
		if (!RenderPageToTexture(*pd, pages[i].drawMindMap, pages[i].drawTable, tex))
			continue;

		// 输出到纹理后确认尺寸有效，避免写出 0 字节或损坏的图片文件
		Vector2u texSize = tex.getSize();
		if (texSize.x == 0 || texSize.y == 0)
			continue;

		wstring outPath = dir + L"\\" + to_wstring(i + 1) + L"." + ext;
		sf::Image img = tex.copyToImage();
		if (img.getSize().x == 0 || img.getSize().y == 0)
			continue;

		if (img.saveToFile(outPath))
			saved++;
	}

	return saved;
}

#pragma endregion

//辅助函数
#pragma region MyRegion

static void SetWindowClassIconFromExe(sf::Window& window, int resId = 1)
{
	HWND hwnd = static_cast<HWND>(window.getNativeHandle());
	HINSTANCE hInst = GetModuleHandle(nullptr);

	// 大图标（Alt+Tab / 任务栏大视图）
	HICON hBig = (HICON)LoadImage(
		hInst,
		MAKEINTRESOURCE(resId),
		IMAGE_ICON,
		GetSystemMetrics(SM_CXICON),
		GetSystemMetrics(SM_CYICON),
		LR_DEFAULTCOLOR);
	// 小图标（标题栏 / 任务管理器进程页）
	HICON hSmall = (HICON)LoadImage(
		hInst,
		MAKEINTRESOURCE(resId),
		IMAGE_ICON,
		GetSystemMetrics(SM_CXSMICON),
		GetSystemMetrics(SM_CYSMICON),
		LR_DEFAULTCOLOR);

	if (hBig)
		SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hBig);
	if (hSmall)
		SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hSmall);

	// 可选：补窗口类图标，防 DefWindowProc 回退
	if (hBig || hSmall) {
		SetClassLongPtr(hwnd, GCLP_HICON, (LONG_PTR)hBig);
		SetClassLongPtr(hwnd, GCLP_HICONSM, (LONG_PTR)hSmall);
	}
}

#pragma endregion

void ShowQR(IMAGE& img,RenWin& window, ShareFile& Share)
{
	RenWin QRWindow;
	XWindow::CreateGraphWindow(QRWindow, L"MiuBarrd分享板书的QR码" ,-1, -1, WindowSize.x / 2, WindowSize.y / 2,Style::Titlebar | Style::Close);
	XWindow::DWM::SetWindowTitleBarColor(QRWindow, XWindow::GetBackGroundColor());
	XWindow::DWM::SetWindowBorderColor(QRWindow, User::MainColor);
	XWindow::RemoveWindowStyle(QRWindow, WS_MAXIMIZEBOX);
	XWindow::RemoveWindowStyle(QRWindow, WS_MINIMIZEBOX);
	
	//置顶窗口
	SetWindowLongPtrW(QRWindow.getNativeHandle(), GWL_EXSTYLE,
		WS_EX_TOPMOST);
	SetWindowPos(QRWindow.getNativeHandle(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

	static float Scale = WindowSize.x / 8 / (float)img.w;

	while (XMsg::IsOpen(QRWindow))
	{
		XWindow::DelayFps(QRWindow);

		XText::SetFontAdjust(ADJUST_LEFT, ADJUST_TOP);
		XText::SetFontConfig(Color::White, FONTSIZE);
		static int tipx = WindowSize.x / 100, tipy = WindowSize.x / 100;
		XText::Xyprintf(tipx, tipy, L"使用手机的任意QR码扫描器扫描此QR码。", QRWindow);
		XText::SetFontConfig(Color(255,100,100), FONTSIZE);
		XText::Xyprintf(tipx, tipy * 2, L"注意：关闭此页面，链接将会失效。", QRWindow);

		XImage::PutScaleImage(img, WindowSize.x / 4, WindowSize.y / 4, Scale, Scale, QRWindow, 0.5, 0.5);

		XGraph::SetColor(User::MainColor);
		static int w = WindowSize.x / 8, h = WindowSize.x / 8;
		static int lw = WindowSize.x / 200;
		static int r = WindowSize.x / 200;
		XGraph::LineShape::SetLineWidth(lw);
		XGraph::RectangleShape::RoundRect(WindowSize.x / 4 - w / 2, WindowSize.y / 4 - h / 2, w, h, r, QRWindow);

		if (!Share.isRunning())
		{
			Message::ShowMessage("网络配置错误。", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
			XWindow::SetBackGroundColor(User::BackColor);

			break;
		}
	}

	XMsg::ResetCloseMsg();
	XMsg::ClearMsg();
	XMsg::UpdateMsg(window);
}

void WriteFile::Save(RenWin& window,wstring path, wstring ExtName)
{
	wstring extLower = ExtName;
	for (auto& ch : extLower) ch = (wchar_t)towlower(ch);

	XFile::CreateDirectory(path);

	size_t slashPos = path.find_last_of(L"\\/");
	wstring fileName = (slashPos == wstring::npos) ? path : path.substr(slashPos + 1);

	if (extLower != L"mwf")
	{
		if(extLower == L"png")
		{
			int saved = SaveAsImage(path, extLower);

			if (saved > 0)
			{
				if (1 == Message::ShowMessage("已导出图片", "保存成功", ICOTYPE_SUCCESS, { "确定","打开文件夹" }, 1, L"MiuBarrd"))
				{
					ShellExecuteW(nullptr, L"open", L"explorer.exe",
						path.c_str(), nullptr, SW_SHOWNORMAL);
				}
				XWindow::SetBackGroundColor(User::BackColor);
			}
			else
			{
				Message::ShowMessage("导出图片失败", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
				XWindow::SetBackGroundColor(User::BackColor);
			}
			return;
		}
		else
		{
			ShellExecuteW(NULL, L"open", L"MiuBarrdLoader.exe", NULL, NULL, false);

			int saved = SaveAsImage(path, L"png");

			if (saved > 0)
			{
				ShareFile Share(9000);

				if(XFile::Exists(path + L"\\1.png"))
				{
					Share.start(path + L"\\1.png");
					Share.startTunnel();

					IMAGE QR;

					QR.texture = Share.getPublicQRTexture(8, 1);
					Vector2u Size = QR.texture.getSize();
					QR.w = int(Size.x);
					QR.h = int(Size.y);

					if(QR.w > 0 && QR.h > 0)
					{
						HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
						if (IsWindow(hWnd))
						{
							// 发送关闭消息
							SendMessageW(hWnd, WM_CLOSE, 0, 0);
						}

						ShowQR(QR, window, Share);
					}
					else
					{
						Message::ShowMessage("转换QR码失败", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
						XWindow::SetBackGroundColor(User::BackColor);
					}

					ShellExecuteW(NULL, L"open", L"MiuBarrdLoader.exe", NULL, NULL, false);

					Share.stop();
					Share.stopTunnel();

					HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
					if (IsWindow(hWnd))
					{
						// 发送关闭消息
						SendMessageW(hWnd, WM_CLOSE, 0, 0);
					}

					SetWindowClassIconFromExe(window);
				}
				else
				{
					Message::ShowMessage("配置路径失败：" + path, "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
					XWindow::SetBackGroundColor(User::BackColor);
				}
			}
			else
			{
				Message::ShowMessage("由于文件内容配置不当导致保存失败", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
				XWindow::SetBackGroundColor(User::BackColor);
			}

			HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
			if (IsWindow(hWnd))
			{
				// 发送关闭消息
				SendMessageW(hWnd, WM_CLOSE, 0, 0);
			}

			return;
		}
	}

	ofstream save(path + L"\\" + fileName + L".mwf");
	if (!save.is_open())
	{
		Message::ShowMessage("导出图片失败", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
		XWindow::SetBackGroundColor(User::BackColor);
		return;
	}

	for (size_t i = 0; i < PageData.size(); i++)
	{
		if (PageData[i].Data.empty()) continue;

		save << "Page======" << endl;
		auto& page = PageData[i];

		for (size_t k = 0; k < page.Data.size(); k++)
		{
			auto& stroke = page.Data[k];
			for (size_t c = 0; c < stroke.size(); c++)
			{
				auto& d = stroke[c];
				save << "Stroke====== "
					<< d.x << " " << d.y << " " << d.x2 << " " << d.y2 << " "
					<< d.StartX << " " << d.StartY << " "
					<< (int)d.color.r << " " << (int)d.color.g << " "
					<< (int)d.color.b << " " << (int)d.color.a << " "
					<< d.Light << " " << d.TempLayer << " " << d.w << endl;
			}
		}
	}

	save.close();

	if (1 == Message::ShowMessage("已导出图片", "保存成功", ICOTYPE_SUCCESS, { "确定","打开文件夹" }, 1, L"MiuBarrd"))
	{
		ShellExecuteW(nullptr, L"open", L"explorer.exe",
			path.c_str(), nullptr, SW_SHOWNORMAL);
	}
	XWindow::SetBackGroundColor(User::BackColor);
}

void WriteFile::Load(wstring path)
{
	ifstream file(path);
	if (!file.is_open())
	{
		RightMessage::ShowMessage(L"打开板书文件失败", L"加载板书", RightMessageType_ERROR, false);
		BottomMessage::AddMessage(110, L"加载板书失败", BottomMessageType_ERROR, 240);
		return;
	}

	XWindow::SetBackGroundColor(User::BackColor);

	PageData.clear();

	string line;
	int curPageIndex = -1;

	while (getline(file, line))
	{
		if (line.find("Page======") == 0)
		{
			PageData.push_back(PageDataS());
			Write::TotalPage += 1;
			curPageIndex = (int)PageData.size() - 1;
		}
		else if (line.find("Stroke======") == 0)
		{
			if (curPageIndex < 0 || curPageIndex >= (int)PageData.size()) continue;

			WriteData d;
			istringstream iss(line.substr(12));

			int ir = 255, ig = 255, ib = 255, ia = 255;
			if (!(iss >> d.x >> d.y >> d.x2 >> d.y2
				>> d.StartX >> d.StartY
				>> ir >> ig >> ib >> ia
				>> d.Light >> d.TempLayer >> d.w))
			{
				continue;
			}

			d.color = Color(ir, ig, ib, ia);

			// 与落笔写入保持相同的分块策略：当前块写满 MAX_MEMORY_BLOCK 才另起一块，
			// 否则 GetSize() 按 (块数 - 1) * MAX_MEMORY_BLOCK 估算会严重虚高
			auto& pageData = PageData[curPageIndex].Data;
			if (pageData.empty() || pageData.back().size() >= MAX_MEMORY_BLOCK)
				pageData.emplace_back();

			pageData.back().push_back(d);
		}
	}

	PageData.erase(
		remove_if(PageData.begin(), PageData.end(),
			[](const PageDataS& p)
			{
				if (p.Data.empty()) return true;
				for (size_t i = 0; i < p.Data.size(); ++i)
					if (!p.Data[i].empty()) return false;
				return true;
			}),
		PageData.end());

	if (PageData.empty())
		PageData.push_back(PageDataS());

	Write::TotalPage = (int)PageData.size();
	if (Write::Page < 0) Write::Page = 0;
	if (Write::Page > Write::TotalPage - 1) Write::Page = Write::TotalPage - 1;

	file.close();
	BottomMessage::AddMessage(110, L"已加载板书", BottomMessageType_SUCCESS, 240);

	FlushWriteLayer = FlushImageLayer = true;
}

#pragma endregion

//共享展台
#pragma region MyRegion

ShareCamera ShareCameraA;

void ShowShareCameraQR(IMAGE& img, RenWin& window, ShareCamera& Share)
{
	RenWin QRWindow;
	XWindow::CreateGraphWindow(QRWindow, L"手机投屏", -1, -1, WindowSize.x / 2, WindowSize.y / 2, Style::Titlebar | Style::Close);
	XWindow::DWM::SetWindowTitleBarColor(QRWindow, XWindow::GetBackGroundColor());
	XWindow::DWM::SetWindowBorderColor(QRWindow, User::MainColor);
	XWindow::RemoveWindowStyle(QRWindow, WS_MAXIMIZEBOX);
	XWindow::RemoveWindowStyle(QRWindow, WS_MINIMIZEBOX);

	//置顶窗口
	SetWindowLongPtrW(QRWindow.getNativeHandle(), GWL_EXSTYLE,
		WS_EX_TOPMOST);
	SetWindowPos(QRWindow.getNativeHandle(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

	static float Scale = WindowSize.x / 5 / (float)img.w;

	while (XMsg::IsOpen(QRWindow))
	{
		XWindow::DelayFps(QRWindow);

		XText::SetFontAdjust(ADJUST_LEFT, ADJUST_TOP);
		XText::SetFontConfig(Color::White, FONTSIZE);
		static int tipx = WindowSize.x / 100, tipy = WindowSize.x / 100;
		XText::Xyprintf(tipx, tipy, L"使用手机的任意QR码扫描器扫描此QR码以实现投屏。", QRWindow);

		XImage::PutScaleImage(img, WindowSize.x / 4, WindowSize.y / 4, Scale, Scale, QRWindow, 0.5, 0.5);

		XGraph::SetColor(User::MainColor);
		static int w = WindowSize.x / 5, h = WindowSize.x / 5;
		static int lw = WindowSize.x / 200;
		static int r = WindowSize.x / 200;
		XGraph::LineShape::SetLineWidth(lw);
		XGraph::RectangleShape::RoundRect(WindowSize.x / 4 - w / 2, WindowSize.y / 4 - h / 2, w, h, r, QRWindow);

		if (!Share.isRunning())
		{
			Message::ShowMessage("网络配置错误。", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
			XWindow::SetBackGroundColor(User::BackColor);

			break;
		}
	}

	XMsg::ResetCloseMsg();
	XMsg::ClearMsg();
	XMsg::UpdateMsg(window);
}

void WriteCamera::ManageShareCamera(RenWin& window)
{
	EnableShareCamera = !EnableShareCamera;

	if(EnableShareCamera)
	{
		ShareCameraA.Init(9000);

		if (!ShareCameraA.start())
		{
			EnableShareCamera = false;

			BottomMessage::AddMessage(301, L"无法打开手机投屏", BottomMessageType_ERROR);
			RightMessage::ShowMessage(L"无法打开手机投屏", L"手机投屏", RightMessageType_ERROR, true);

			HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
			if (IsWindow(hWnd))
			{
				// 发送关闭消息
				SendMessageW(hWnd, WM_CLOSE, 0, 0);
			}
		}
		else
		{
			while (!ShareCameraA.isRunning())
			{
				::Sleep(10);
			}

			IMAGE QR;

			QR.texture = ShareCameraA.getQRTexture(8, 1);
			Vector2u Size = QR.texture.getSize();
			QR.w = int(Size.x);
			QR.h = int(Size.y);

			if (QR.w > 0 && QR.h > 0)
			{
				HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
				if (IsWindow(hWnd))
				{
					// 发送关闭消息
					SendMessageW(hWnd, WM_CLOSE, 0, 0);
				}

				ShowShareCameraQR(QR, window, ShareCameraA);
			}
			else
			{
				Message::ShowMessage("转换QR码失败", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
				XWindow::SetBackGroundColor(User::BackColor);
			}

		}
	}
	else
	{
		ShareCameraA.requestExitCamera();
		ShareCameraA.stop();
	}
}
#pragma endregion

//展台
#pragma region MyRegion

EV StartScale;

void WriteCamera::Start()
{
	static int InitW = 3264,InitH = 2448;

	int DI = 0;
	ifstream DeviceIndex("DeviceIndex.ini");
	if (DeviceIndex.is_open())
	{
		DeviceIndex >> DI;
		DeviceIndex.close();
	}
	else
	{
		DeviceIndex.close();

		ofstream DeviceIndexInit("DeviceIndex.ini");
		DeviceIndexInit << "0";

		DeviceIndexInit.close();
	}

	if (!CameraManager::Init(DI, InitW, InitH))
	{
		WriteCamera::EnableWriteCamera = false;

		BottomMessage::AddMessage(301, L"无法打开视频展台", BottomMessageType_ERROR);
		RightMessage::ShowMessage(L"无法打开视频展台", L"视频展台", RightMessageType_ERROR, true);
	}
	else
	{
		WriteCamera::EnableWriteCamera = true;
	}
}

EV AutoPhotoTipY;
void WriteCamera::Draw(RenWin& window)
{
	auto& pd = GetCurPage();

	if (!WriteCamera::EnableWriteCamera || Write::Page != 0)
	{
		EnableAutoPhoto = false;
		return;
	}

	//初始动画
	StartScale.UpdateAnimation(XEase::EaseBasic::easeOut, 4);

	float Scale = pd.Scale / 100.0;

	static int WW = WindowSize.x / 2, WH = WindowSize.y / 2;

	float dx = (pd.CameraPos.x + WW) * Scale;
	float dy = (pd.CameraPos.y + WH) * Scale;

	if(!EnableShareCamera)
	{
		CameraManager::DrawCameraImage(
			dx, dy, Scale * StartScale.value / 100.0,
			window);

		static bool DebugOut = false;
		if (!DebugOut)
		{
			DebugClass::PushMsg(L"Camera Size_ " + to_wstring(CameraManager::GetW()) + L" " + to_wstring(CameraManager::GetH()));
			DebugOut = true;
		}
	}
	else
	{
		static IMAGE img;

		ShareCameraA.updateTexture(img.texture);
		Vector2u Size = img.texture.getSize();
		img.w = int(Size.x);
		img.h = int(Size.y);

		

		XImage::PutScaleImage(img, dx, dy, Scale, Scale, window, 0.5, 0.5);
	}

	if (CameraManager::NeedAutoPhoto()) PhotoImage();

	AutoPhotoTipY.UpdateAnimation(XEase::EaseBasic::easeOut, 4);

	static int MaxAutoPhotoTipY = WindowSize.y * 0.9;
	if (AutoPhotoTipY.value < MaxAutoPhotoTipY)
	{
		static int BorderAlpha = 0;
		static bool NeedBorderAlphaUp = true;
		static const int SPEED = 4;

		if (NeedBorderAlphaUp)
		{
			if (BorderAlpha + SPEED < 255) BorderAlpha += SPEED;
			else
			{
				BorderAlpha = 255;
				NeedBorderAlphaUp = false;
			}
		}
		else
		{
			if (BorderAlpha - SPEED > 0) BorderAlpha -= SPEED;
			else
			{
				BorderAlpha = 0;
				NeedBorderAlphaUp = true;
			}
		}

		XGraph::SetFillColor(Color(30, 30, 30, 150));
		static int w = WindowSize.x / 4, h = WindowSize.y / 15,r = WindowSize.x / 200;
		static int x = WindowSize.x / 2 - w / 2;
		XGraph::RectangleShape::FillRoundRect_WithoutBorder(x, AutoPhotoTipY.value, w, h, r, window);
		Color color = User::MainColor;
		color.a = BorderAlpha;
		XGraph::SetColor(color);
		static int lw = WindowSize.x / 600;
		XGraph::LineShape::SetLineWidth(lw);
		XGraph::RectangleShape::RoundRect(x, AutoPhotoTipY.value, w, h, r, window);

		XGraph::SetColor(User::MainColor);
		XGraph::LineShape::SetLineWidth(lw * 3);
		float TimeA = CameraManager::GetAutoPhotoTime();
		XGraph::LineShape::Line(x + w / 2 - w / 2 * TimeA, AutoPhotoTipY.value + h, x + w / 2 + w / 2 * TimeA, AutoPhotoTipY.value + h, window);

		XText::SetFontConfig(Color::White, FONTSIZE * 1.5);
		XText::SetFontAdjust(ADJUST_CENTER, ADJUST_CENTER);
		XText::Xyprintf(WindowSize.x / 2, AutoPhotoTipY.value + h / 2, L"自动拍照，请保持静止", window);
	}
}

void WriteCamera::Stop()
{
	CameraManager::Stop();
	WriteCamera::EnableWriteCamera = false;
}

bool WriteCamera::Manage()
{
	if (WriteCamera::EnableWriteCamera) Stop();
	else Start();

	if (WriteCamera::EnableWriteCamera) BottomMessage::AddMessage(201, L"已加载展台", BottomMessageType_INFO);
	else BottomMessage::AddMessage(201, L"已关闭展台", BottomMessageType_INFO);

	static int LastPage = Write::Page;
	static int LastTotalPage = Write::TotalPage;
	if (WriteCamera::EnableWriteCamera) 
	{
		LastPage = Write::Page;
		LastTotalPage = Write::TotalPage;
		Write::Page = 0;
		Write::TotalPage = CameraPageData.size();

		AutoPhotoTipY.SetAnimationStartValue(WindowSize.y);

		StartScale.SetAnimationStartValue(70);
		StartScale.SetAnimation(100, 120);
	}
	else
	{
		Write::Page = LastPage;
		Write::TotalPage = LastTotalPage;
	}

	FrontAlpha = 255;
	
	FlushImageLayer = FlushWriteLayer = true;
	
	Tool::UpdatePage();

	return WriteCamera::EnableWriteCamera;
}

bool WriteCamera::IsRun()
{
	return WriteCamera::EnableWriteCamera;
}

void WriteCamera::PhotoImage()
{
	if(Write::Page == 0)
	{
		// 先取图再切页：tex 只在 Write::Page == 0 时由 WriteCamera::Draw 刷新，
		// 若先切页会取到上一帧甚至空纹理
		CameraPageData.emplace_back();

		auto& newPage = CameraPageData.back();

		newPage.Images.emplace_back();

		CameraManager::Get(newPage.Images[0].img);
		newPage.Images[0].w = CameraManager::GetW();
		newPage.Images[0].h = CameraManager::GetH();
		newPage.Images[0].pos.x = WindowSize.x / 2;
		newPage.Images[0].pos.y = WindowSize.y / 2;

		newPage.Images[0].rote = CameraManager::Rotation.value;

		ImgScan::Correct(newPage.Images[0].img.texture);


		Write::TotalPage = CameraPageData.size();

		FlushImageLayer = FlushWriteLayer = true;

		Tool::UpdatePage();

		FrontAlpha = 255;

		BottomMessage::AddMessage(201, L"已保存到相册", BottomMessageType_SUCCESS);

		Tool::ShowPhotoWindow();
	}
	else
	{
		Write::Page = 0;

		Tool::UpdateCameraControl();

		CameraManager::SleepUpdate(0);

		FlushImageLayer = FlushWriteLayer = true;
	}

	Tool::UpdatePage();

	
}

void WriteCamera::Rote()
{
	if (!WriteCamera::EnableWriteCamera) return;

	if (Write::Page == 0)
	{
		CameraManager::Rote();
	}
	else
	{
		CameraPageData[Write::Page].Images[0].rote -= 90;
		if (CameraPageData[Write::Page].Images[0].rote <= -360) CameraPageData[Write::Page].Images[0].rote += 360;

		FlushImageLayer = true;
	}
}

void WriteCamera::ManageAutoPhoto()
{
	EnableAutoPhoto = !EnableAutoPhoto;

	if (EnableAutoPhoto)
	{
		BottomMessage::AddMessage(401, L"开始自动拍照", BottomMessageType_INFO);

		AutoPhotoTipY.SetAnimation(WindowSize.y * 0.65,30);

		if (Write::Page > 0) Write::GoToPage(0);
	}
	else
	{
		BottomMessage::AddMessage(401, L"停止自动拍照", BottomMessageType_INFO);
		AutoPhotoTipY.SetAnimation(WindowSize.y, 30);
	}
}

IMAGE& WriteCamera::GetPhoto(int page)
{
	if (page < 1) page = 1;

	return CameraPageData[page].Images[0].img;
}

int WriteCamera::GetRote(int page)
{
	if (page < 1) page = 1;

	return CameraPageData[page].Images[0].rote;
}

#pragma endregion

//手机图片上传
#pragma region MyRegion

// 手机图片上传服务实例：整个板书模块共用一份，避免重复占用端口
ShareImage ShareImageA;

// 本次共享期间已接收的手机图片总数（0 表示尚未收到图片）
int ShareWriteImage::ShareImageRecvTotal = 0;

// 最近一次接收图片的序号，从 1 开始，与 ShareImageRecvTotal 组成进度显示
int ShareWriteImage::ShareImageRecvIndex = 0;

// showPublic 为 true 时展示公网地址二维码，否则展示局域网地址二维码。
// 两种模式复用同一窗口布局，仅在提示文案与错误判断上有差异。
void ShowShareImageQR(IMAGE& img, RenWin& window, ShareImage& Share, bool showPublic)
{
	RenWin QRWindow;
	XWindow::CreateGraphWindow(QRWindow, L"手机传图", -1, -1, WindowSize.x / 2, WindowSize.y / 2, Style::Titlebar | Style::Close);
	XWindow::DWM::SetWindowTitleBarColor(QRWindow, XWindow::GetBackGroundColor());
	XWindow::DWM::SetWindowBorderColor(QRWindow, User::MainColor);
	XWindow::RemoveWindowStyle(QRWindow, WS_MAXIMIZEBOX);
	XWindow::RemoveWindowStyle(QRWindow, WS_MINIMIZEBOX);

	//置顶窗口
	SetWindowLongPtrW(QRWindow.getNativeHandle(), GWL_EXSTYLE, WS_EX_TOPMOST);
	SetWindowPos(QRWindow.getNativeHandle(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

	static float Scale = WindowSize.x / 8 / (float)img.w;

	while (XMsg::IsOpen(QRWindow))
	{
		XWindow::DelayFps(QRWindow);

		XText::SetFontAdjust(ADJUST_LEFT, ADJUST_TOP);
		XText::SetFontConfig(Color::White, FONTSIZE);
		static int tipx = WindowSize.x / 100, tipy = WindowSize.x / 100;

		// 公网模式下手机可能不在同一局域网，提示语与地址都要区分开
		XText::Xyprintf(tipx, tipy,
			showPublic
				? L"使用手机扫描此QR码，用移动网络也可从相册上传图片到板书。"
				: L"使用手机扫描此QR码，即可从相册选择图片上传到板书。",
			QRWindow);

		XText::SetFontConfig(Color(255, 100, 100), FONTSIZE);
		XText::Xyprintf(tipx, tipy * 2,
			showPublic
				? L"注意：不要在传输过程中关闭此窗口，否则链接将会失效。"
				: L"注意：关闭此页面，链接将会失效。",
			QRWindow);

		XImage::PutScaleImage(img, WindowSize.x / 4, WindowSize.y / 4, Scale, Scale, QRWindow, 0.5, 0.5);

		XGraph::SetColor(User::MainColor);
		static int w = WindowSize.x / 8, h = WindowSize.x / 8;
		static int lw = WindowSize.x / 200;
		static int r = WindowSize.x / 200;
		XGraph::LineShape::SetLineWidth(lw);
		XGraph::RectangleShape::RoundRect(WindowSize.x / 4 - w / 2, WindowSize.y / 4 - h / 2, w, h, r, QRWindow);

		//显示进度
		XText::SetFontConfig(Color::White, FONTSIZE);
		XText::SetFontAdjust(ADJUST_CENTER, ADJUST_TOP);
		XText::Xyprintf(WindowSize.x / 4, WindowSize.y * 0.4,
			L"接收到图片：" + to_wstring(Share.getReceivedImageCount()), QRWindow);

		// 公网模式额外要求隧道仍然存活，隧道断开则链接立即失效
		bool alive = showPublic ? (Share.isRunning() && Share.isTunnelRunning())
			: Share.isRunning();

		if (!alive)
		{
			Message::ShowMessage("网络配置错误。", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
			XWindow::SetBackGroundColor(User::BackColor);

			break;
		}
	}

	XMsg::ResetCloseMsg();
	XMsg::ClearMsg();
	XMsg::UpdateMsg(window);
}

void ShareWriteImage::ManageShareImage(RenWin& window)
{
	// 端口从 9100 起找空闲端口，避免与投屏服务（9000）冲突
	ShareImageA.Init(ShareImage::findAvailablePort(9100));

	if (!ShareImageA.start())
	{
		BottomMessage::AddMessage(302, L"无法打开手机传图", BottomMessageType_ERROR);
		RightMessage::ShowMessage(L"无法打开手机传图", L"手机传图", RightMessageType_ERROR, true);
		return;
	}

	ShellExecuteW(NULL, L"open", L"MiuBarrdLoader.exe", NULL, NULL, false);

	// 优先尝试内网穿透：手机与 PC 不在同一局域网时仍可上传。
	// 隧道依赖 Net/cloudflared.exe，缺失或超时会自动退回局域网二维码。
	bool usePublic = ShareImageA.startTunnel();

	IMAGE QR;
	QR.texture = usePublic ? ShareImageA.getPublicQRTexture(8, 1)
		: ShareImageA.getQRTexture(8, 1);
	Vector2u Size = QR.texture.getSize();
	QR.w = int(Size.x);
	QR.h = int(Size.y);

	if (QR.w > 0 && QR.h > 0)
	{
		HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
		if (IsWindow(hWnd))
		{
			// 发送关闭消息
			SendMessageW(hWnd, WM_CLOSE, 0, 0);
		}

		ShowShareImageQR(QR, window, ShareImageA, usePublic);
	}
	else
	{
		Message::ShowMessage("转换QR码失败", "保存失败", ICOTYPE_ERROR, { "确定" }, 3, L"MiuBarrd");
		XWindow::SetBackGroundColor(User::BackColor);
	}

	ShellExecuteW(NULL, L"open", L"MiuBarrdLoader.exe", NULL, NULL, false);

	// 关闭共享时先停隧道再停 HTTP 服务，避免转发指向已关闭的本地端口
	ShareImageA.requestExitCamera();
	ShareImageA.stopTunnel();
	ShareImageA.stop();

	HWND hWnd = FindWindowW(NULL, L"MiuBarrdLoader");
	if (IsWindow(hWnd))
	{
		// 发送关闭消息
		SendMessageW(hWnd, WM_CLOSE, 0, 0);
	}

	PollShareImage();

	if (WriteCamera::EnableShareCamera) Tool::ShowPhotoWindow();
}

void ShareWriteImage::PollShareImage()
{
	// 关共享时由 ManageShareImage 末尾统一调用一次：此时服务已停止，
	// 把队列里所有残留图片一次性推入页面，避免已上传的图片丢失。
	// 本函数不再作为逐帧轮询使用，因此不设数量上限。
	if (!ShareImageA.hasUploadedImage())
	{
		return;
	}

	// 单次加锁整体换出队列，避免「边取边被服务器线程入队」导致的数量抖动
	std::vector<SharedImage> batch = ShareImageA.popAllUploadedImages();
	if (batch.empty()) return;

	for (SharedImage& data : batch)
	{
		if (!data.valid || data.data.empty()) continue;

		// 手机传来的字节流直接解码成纹理，不落盘，避免产生临时文件
		IMAGE img;
		if (!img.texture.loadFromMemory(data.data.data(), data.data.size())) continue;

		Vector2u Size = img.texture.getSize();
		if (Size.x == 0 || Size.y == 0) continue;

		img.w = int(Size.x);
		img.h = int(Size.y);

		// 目标数据容器必须与当前视图一致：展台模式下页面数据走 CameraPageData，
		// 普通板书页走 PageData，否则图片会写进当前不显示的那份数据里。
		//
		// 注意：不能直接 Write::MakeNewPage() —— 它只给 PageData 追加页面，
		// 而 CameraPageData 的元素数由拍照时的 emplace_back 决定。展台模式下
		// Write::Page 可能大于 CameraPageData.size() - 1，直接下标访问会越界崩溃。
		// 因此这里对两份数据分别建页：始终保证 PageData 有对应页，展台模式再
		// 通过 resize 补足 CameraPageData，使 Write::Page 在两侧都合法。
		Write::MakeNewPage();

		if (WriteCamera::EnableWriteCamera)
		{
			// resize 只在不足时扩容，已存在的页（相册照片）保持原样不被清空
			if (CameraPageData.size() <= size_t(Write::Page))
			{
				CameraPageData.resize(size_t(Write::Page) + 1);
			}
		}

		// MakeNewPage / resize 都可能触发 vector 扩容，
		// 因此引用必须在建页之后再获取，不能提前缓存。
		PageDataS& page = WriteCamera::EnableWriteCamera
			? CameraPageData[Write::Page]
			: PageData[Write::Page];
		page.Images.clear();
		page.Images.emplace_back();

		ImageStruct& target = page.Images.back();
		target.path.clear();
		target.img = img;
		target.rote = 0;

		target.w = img.w;
		target.h = img.h;

		// 图片过大时按窗口比例等比缩放，保证初始可见
		const float kMaxRatio = 0.7f;
		if (target.h > WindowSize.y * kMaxRatio)
		{
			target.w = int(img.w * WindowSize.y * kMaxRatio / target.h);
			target.h = int(WindowSize.y * kMaxRatio);
		}
		if (target.w > WindowSize.x * kMaxRatio)
		{
			target.h = int(target.h * WindowSize.x * kMaxRatio / target.w);
			target.w = int(WindowSize.x * kMaxRatio);
		}

		// 按「0 位移 + 100% 缩放」计算居中：此时期望的绘制结果里
		// CameraPos 视为 (0,0)、Scale 视为 1.0，故屏幕坐标 = pos + 尺寸/2，
		// 直接反解 pos = 窗口中心 - 半宽高即可。
		// 注意：这里只计算坐标，不修改 page.CameraPos / page.Scale，
		// 视图状态由页面自身维护，避免影响其他内容的显示位置。
		target.pos.x = int(WindowSize.x / 2) - target.w / 2;
		target.pos.y = int(WindowSize.y / 2) - target.h / 2;

		// 进度统计：总数累加，序号取服务器分配的 seq（从 1 开始），
		// 供 DrawShareImageTip 显示「已接收图片：n/m」。
		ShareImageRecvTotal += 1;
		ShareImageRecvIndex = int(data.seq);
	}

	// 一次性推入完成后统一刷新图层与页签，避免逐张刷新造成的闪烁
	FlushImageLayer = true;
	FlushWriteLayer = true;
	Tool::UpdatePage();

	BottomMessage::AddMessage(303, L"已接收手机图片", BottomMessageType_SUCCESS);
}

#pragma endregion

int WriteUsage::GetSize()
{
	if (!GetCurPage().Data.empty())
	{
		return (GetCurPage().Data.size() - 1) * MAX_MEMORY_BLOCK + GetCurPage().Data.back().size();
	}
	else
	{
		return 0;
	}
}