#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <ctime>
#include <string>
#include <vector>

constexpr float Ceiling = 10.6f;
constexpr float CubeX = -4.4f;
constexpr float CubeHalf = 0.39f;
constexpr float GateHalf = 0.69f;
constexpr float GapHalf = 1.65f;
constexpr float GateSpacing = 6.4f;
constexpr float Gravity = 15.0f;
constexpr float JumpSpeed = 5.7f;

struct Gate {
    float x;
    float gapY;
    bool counted;
};

enum class Phase { Ready, Playing, Lost };

struct Game {
    Phase phase = Phase::Ready;
    float y = 5.0f;
    float velocity = 0.0f;
    float distance = 0.0f;
    int score = 0;
    int best = 0;
    std::array<Gate, 7> gates{};
} game;

float randomGap()
{
    return 3.2f + 4.1f * (std::rand() / static_cast<float>(RAND_MAX));
}

void resetGame()
{
    game.phase = Phase::Ready;
    game.y = 5.0f;
    game.velocity = 0.0f;
    game.distance = 0.0f;
    game.score = 0;
    float x = 4.0f;
    for (Gate& gate : game.gates) {
        gate = {x, randomGap(), false};
        x += GateSpacing;
    }
    game.gates.front().gapY = 5.0f;
}

void flap()
{
    if (game.phase == Phase::Lost)
        resetGame();
    game.phase = Phase::Playing;
    game.velocity = JumpSpeed;
}

bool hitsGate(const Gate& gate)
{
    const bool overlapsX = std::abs(gate.x - CubeX) < GateHalf + CubeHalf;
    const bool outsideGap = game.y - CubeHalf < gate.gapY - GapHalf
                         || game.y + CubeHalf > gate.gapY + GapHalf;
    return overlapsX && outsideGap;
}

void updateGame(float dt)
{
    if (game.phase != Phase::Playing)
        return;

    game.velocity -= Gravity * dt;
    game.y += game.velocity * dt;
    const float speed = 4.2f + 0.12f * std::min(game.score, 15);
    game.distance += speed * dt;

    if (game.y - CubeHalf < 0.0f || game.y + CubeHalf > Ceiling) {
        game.phase = Phase::Lost;
        return;
    }

    float rightmost = game.gates.front().x;
    for (Gate& gate : game.gates) {
        gate.x -= speed * dt;
        rightmost = std::max(rightmost, gate.x);
        if (hitsGate(gate)) {
            game.phase = Phase::Lost;
            return;
        }
        if (!gate.counted && gate.x + GateHalf < CubeX - CubeHalf) {
            gate.counted = true;
            ++game.score;
            game.best = std::max(game.best, game.score);
        }
    }

    for (Gate& gate : game.gates) {
        if (gate.x < -18.0f) {
            rightmost += GateSpacing;
            gate = {rightmost, randomGap(), false};
        }
    }
}

struct Color { float r, g, b; };

void shade(Color color, float light)
{
    glColor3f(color.r * light, color.g * light, color.b * light);
}

// A unit cube centered at the origin. Each face has its own shade.
void drawUnitCube(Color color)
{
    glBegin(GL_QUADS);
    shade(color, 0.85f);
    glVertex3f(-.5f,-.5f,.5f); glVertex3f(.5f,-.5f,.5f);
    glVertex3f(.5f,.5f,.5f); glVertex3f(-.5f,.5f,.5f);
    shade(color, 0.52f);
    glVertex3f(.5f,-.5f,-.5f); glVertex3f(-.5f,-.5f,-.5f);
    glVertex3f(-.5f,.5f,-.5f); glVertex3f(.5f,.5f,-.5f);
    shade(color, 0.68f);
    glVertex3f(.5f,-.5f,.5f); glVertex3f(.5f,-.5f,-.5f);
    glVertex3f(.5f,.5f,-.5f); glVertex3f(.5f,.5f,.5f);
    shade(color, 0.70f);
    glVertex3f(-.5f,-.5f,-.5f); glVertex3f(-.5f,-.5f,.5f);
    glVertex3f(-.5f,.5f,.5f); glVertex3f(-.5f,.5f,-.5f);
    shade(color, 1.0f);
    glVertex3f(-.5f,.5f,.5f); glVertex3f(.5f,.5f,.5f);
    glVertex3f(.5f,.5f,-.5f); glVertex3f(-.5f,.5f,-.5f);
    shade(color, 0.45f);
    glVertex3f(-.5f,-.5f,-.5f); glVertex3f(.5f,-.5f,-.5f);
    glVertex3f(.5f,-.5f,.5f); glVertex3f(-.5f,-.5f,.5f);
    glEnd();
}

void box(float x, float y, float z, float w, float h, float d, Color color)
{
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(w, h, d);
    drawUnitCube(color);
    glPopMatrix();
}

void drawGate(const Gate& gate)
{
    const float bottom = gate.gapY - GapHalf;
    const float top = gate.gapY + GapHalf;
    const Color teal{.25f, .73f, .62f};
    const Color rim{.39f, .87f, .74f};
    constexpr float rimHeight = .26f;
    const float lowerShaft = bottom - rimHeight;
    const float upperShaft = Ceiling - top - rimHeight;
    // The shafts end where the rims begin. Their exterior faces do not overlap.
    box(gate.x, lowerShaft / 2, 0, GateHalf * 2, lowerShaft, 1.35f, teal);
    box(gate.x, Ceiling - upperShaft / 2, 0, GateHalf * 2, upperShaft, 1.35f, teal);
    box(gate.x, bottom - rimHeight / 2, 0, GateHalf * 2, rimHeight, 1.65f, rim);
    box(gate.x, top + rimHeight / 2, 0, GateHalf * 2, rimHeight, 1.65f, rim);
}

GLuint panorama = 0;
float panoramaAspect = 1.0f;

bool loadPanorama(HDC dc)
{
    wchar_t fileName[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, fileName, MAX_PATH);
    if (!length || length >= MAX_PATH)
        return false;
    std::wstring path(fileName, length);
    path.resize(path.find_last_of(L"\\") + 1);
    path += L"panorama.bmp";

    const HBITMAP image = static_cast<HBITMAP>(LoadImageW(nullptr, path.c_str(),
        IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION));
    if (!image)
        return false;

    BITMAP bitmap{};
    GetObjectW(image, sizeof(bitmap), &bitmap);
    const int width = bitmap.bmWidth;
    const int height = bitmap.bmHeight;
    if (width <= 0 || height <= 0) {
        DeleteObject(image);
        return false;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
    const int rows = GetDIBits(dc, image, 0, height, pixels.data(), &info, DIB_RGB_COLORS);
    DeleteObject(image);
    if (rows != height)
        return false;

    panoramaAspect = static_cast<float>(width) / height;
    glGenTextures(1, &panorama);
    glBindTexture(GL_TEXTURE_2D, panorama);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    // Windows stores these pixels in BGRA order.
    constexpr GLenum Bgra = 0x80E1;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, Bgra,
        GL_UNSIGNED_BYTE, pixels.data());
    return true;
}

void drawPanorama(float windowAspect)
{
    if (!panorama)
        return;
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Crop symmetrically instead of stretching the image with the window.
    const float halfU = .5f * std::min(1.0f, windowAspect / panoramaAspect);
    const float halfV = .5f * std::min(1.0f, panoramaAspect / windowAspect);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, panorama);
    glColor3f(1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(.5f - halfU, .5f - halfV); glVertex2f(-1, -1);
    glTexCoord2f(.5f + halfU, .5f - halfV); glVertex2f(1, -1);
    glTexCoord2f(.5f + halfU, .5f + halfV); glVertex2f(1, 1);
    glTexCoord2f(.5f - halfU, .5f + halfV); glVertex2f(-1, 1);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

void drawScenery()
{
    box(1, -.25f, 0, 63, .5f, 2.6f, {.65f, .84f, .90f});
    box(0, .015f, 0, 60, .03f, 2.3f, {.86f, .95f, .97f});
    const float offset = std::fmod(game.distance, 2.3f);
    for (int i = -10; i <= 14; ++i)
        box(i * 2.3f - offset, .035f, 1.1f, .64f, .025f, .055f, {.42f, .64f, .74f});
}

constexpr int FontListCount = 0x460;
struct TextLine {
    std::wstring text;
    int width = 0;
};

TextLine lossTitle{L"Проигрыш"};
TextLine restartHint{L"пробел или лкм - заново"};
TextLine readyTitle{L"Пролетай между воротами"};
TextLine readyHint{L"Пробел или щелчок - прыжок"};
GLuint fontBase = 0;
GLuint lossFontBase = 0;

GLuint createBitmapFont(HDC dc, int size, std::initializer_list<TextLine*> lines)
{
    const GLuint base = glGenLists(FontListCount);
    const HFONT font = CreateFontW(-size, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
        DEFAULT_PITCH, L"Comic Sans MS");
    const HGDIOBJ previousFont = SelectObject(dc, font);
    wglUseFontBitmapsW(dc, 32, 96, base + 32);
    wglUseFontBitmapsW(dc, 0x400, 0x60, base + 0x400);
    for (TextLine* line : lines) {
        SIZE extent{};
        GetTextExtentPoint32W(dc, line->text.c_str(), static_cast<int>(line->text.size()), &extent);
        line->width = extent.cx;
    }
    SelectObject(dc, previousFont);
    DeleteObject(font);
    return base;
}

void textAt(int x, int y, const std::wstring& text, GLuint base)
{
    glRasterPos2i(x, y);
    glListBase(base);
    glCallLists(static_cast<GLsizei>(text.size()), GL_UNSIGNED_SHORT, text.data());
}

void outlinedText(int x, int y, const std::wstring& text, GLuint base, Color color,
    int outlineWidth)
{
    glColor3f(0, 0, 0);
    for (int dy = -outlineWidth; dy <= outlineWidth; ++dy) {
        for (int dx = -outlineWidth; dx <= outlineWidth; ++dx) {
            if (dx * dx + dy * dy <= outlineWidth * outlineWidth)
                textAt(x + dx, y + dy, text, base);
        }
    }
    shade(color, 1.0f);
    textAt(x, y, text, base);
}

void drawHud(int width, int height)
{
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glColor3f(.11f, .22f, .25f);
    textAt(24, height - 33, L"Флаппи Куб", fontBase);
    textAt(24, height - 64, L"СЧЁТ " + std::to_wstring(game.score)
                          + L"    РЕКОРД " + std::to_wstring(game.best), fontBase);

    if (game.phase == Phase::Lost) {
        outlinedText((width - lossTitle.width) / 2, height / 2 + 8, lossTitle.text,
            lossFontBase, {1, .14f, .14f}, 3);
        outlinedText((width - restartHint.width) / 2, height / 2 - 35, restartHint.text,
            fontBase, {1, 1, 1}, 2);
    } else if (game.phase == Phase::Ready) {
        outlinedText((width - readyTitle.width) / 2, height / 2 + 12, readyTitle.text,
            fontBase, {1, 1, 1}, 2);
        outlinedText((width - readyHint.width) / 2, height / 2 - 20, readyHint.text,
            fontBase, {1, 1, 1}, 2);
    }
}

void render(int width, int height)
{
    glViewport(0, 0, width, height);
    glClearColor(.79f, .88f, .88f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawPanorama(static_cast<float>(width) / height);
    glEnable(GL_DEPTH_TEST);

    // Perspective projection: objects farther away appear smaller.
    const double aspect = static_cast<double>(width) / height;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-.28 * aspect, .28 * aspect, -.28, .28, 1, 100);

    // Look down slightly and turn along the direction of flight.
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0, 0, -25);
    glRotatef(10, 1, 0, 0);
    glRotatef(17, 0, 1, 0);
    glTranslatef(-.5f, -5.15f, 0);

    drawScenery();
    for (const Gate& gate : game.gates)
        drawGate(gate);
    const float side = CubeHalf * 2;
    const float stripe = side / 3;
    box(CubeX, game.y + stripe, 0, side, stripe, side, {1, 1, 1});
    box(CubeX, game.y, 0, side, stripe, side, {.10f, .34f, .92f});
    box(CubeX, game.y - stripe, 0, side, stripe, side, {.96f, .13f, .22f});
    drawHud(width, height);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            PostQuitMessage(0);
            return 0;
        }
        if (wParam == VK_SPACE && !(lParam & (1L << 30))) {
            flap();
            return 0;
        }
        break;
    case WM_LBUTTONDOWN:
        flap();
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool checkGameLogic()
{
    resetGame();
    updateGame(.1f);
    if (game.y != 5.0f || game.score != 0)
        return false;
    flap();
    updateGame(.05f);
    if (game.y <= 5.0f)
        return false;

    game.gates.front() = {CubeX - GateHalf - CubeHalf + .01f, game.y, false};
    updateGame(.02f);
    updateGame(.02f);
    if (game.score != 1 || game.best != 1)
        return false;

    game.gates.front() = {CubeX, game.y + GapHalf + .5f, true};
    updateGame(.02f);
    if (game.phase != Phase::Lost)
        return false;
    flap();
    return game.phase == Phase::Playing && game.score == 0 && game.best == 1;
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--self-test")
        return checkGameLogic() ? 0 : 1;

    const HINSTANCE instance = GetModuleHandleA(nullptr);
    WNDCLASSW windowClass{};
    windowClass.style = CS_OWNDC;
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    windowClass.lpszClassName = L"FlappyCubeWindow";
    RegisterClassW(&windowClass);

    const HWND window = CreateWindowW(L"FlappyCubeWindow", L"Флаппи Куб | OpenGL",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1100, 720,
        nullptr, nullptr, instance, nullptr);
    if (!window)
        return 2;

    const HDC dc = GetDC(window);
    PIXELFORMATDESCRIPTOR format{};
    format.nSize = sizeof(format);
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 32;
    format.cDepthBits = 24;
    const int pixelFormat = ChoosePixelFormat(dc, &format);
    const bool pixelReady = pixelFormat && SetPixelFormat(dc, pixelFormat, &format);
    const HGLRC gl = pixelReady ? wglCreateContext(dc) : nullptr;
    if (!gl || !wglMakeCurrent(dc, gl)) {
        MessageBoxW(window, L"Не удалось запустить OpenGL.", L"Флаппи Куб", MB_ICONERROR);
        if (gl)
            wglDeleteContext(gl);
        ReleaseDC(window, dc);
        DestroyWindow(window);
        return 3;
    }

    fontBase = createBitmapFont(dc, 23, {&restartHint, &readyTitle, &readyHint});
    lossFontBase = createBitmapFont(dc, 67, {&lossTitle});

    const bool panoramaLoaded = loadPanorama(dc);
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    resetGame();
    if (mode != "--smoke")
        ShowWindow(window, SW_SHOW);
    using Clock = std::chrono::steady_clock;
    auto previous = Clock::now();
    bool running = true;
    GLenum renderError = GL_NO_ERROR;
    while (running) {
        MSG event{};
        while (PeekMessageW(&event, nullptr, 0, 0, PM_REMOVE)) {
            if (event.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&event);
            DispatchMessageW(&event);
        }
        if (!running)
            break;

        const auto now = Clock::now();
        const float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        RECT client{};
        GetClientRect(window, &client);
        if (client.right > 0 && client.bottom > 0 && !IsIconic(window)) {
            updateGame(std::min(dt, .033f));
            render(client.right, client.bottom);
            SwapBuffers(dc);
        }
        if (mode == "--smoke") {
            renderError = glGetError();
            break;
        }
        Sleep(8);
    }

    glDeleteTextures(1, &panorama);
    glDeleteLists(fontBase, FontListCount);
    glDeleteLists(lossFontBase, FontListCount);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(gl);
    ReleaseDC(window, dc);
    DestroyWindow(window);
    if (mode == "--smoke" && !panoramaLoaded)
        return 5;
    return renderError == GL_NO_ERROR ? 0 : 4;
}
