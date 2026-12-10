#include "imgui.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdint>

// Virtual Xbox Gamepad State (Matches SDL3 Gamepad / Xbox Duke layout)
struct VirtualXbPad {
    bool a = false;      // Jump / Double Jump
    bool b = false;      // Air Dash / Evade
    bool x = false;      // Light Attack
    bool y = false;      // Heavy Attack
    bool lt = false;     // Lock-on / Guard
    bool rt = false;     // Magic / Spell
    bool start = false;  // Pause
    bool back = false;   // Status / Map
    int16_t lx = 0;      // Left Stick X (Move)
    int16_t ly = 0;      // Left Stick Y (Move)
    int16_t rx = 0;      // Right Stick X (Camera)
    int16_t ry = 0;      // Right Stick Y (Camera)
};

struct TouchBtn {
    const char* label;
    bool* state;
    float normX, normY; // Screen percentage (0.0 to 1.0)
    float radius;
    SDL_FingerID finger = 0;
};

static VirtualXbPad g_XbPad;
static bool g_ShowTouchPad = true;

static SDL_FingerID g_MoveFinger = 0;
static ImVec2 g_MoveOrigin(0, 0);
static ImVec2 g_MoveCurrent(0, 0);

static SDL_FingerID g_CamFinger = 0;
static ImVec2 g_CamLast(0, 0);

static TouchBtn g_TouchButtons[] = {
    {"A",     &g_XbPad.a,     0.88f, 0.82f, 48.0f},
    {"B",     &g_XbPad.b,     0.94f, 0.68f, 48.0f},
    {"X",     &g_XbPad.x,     0.79f, 0.68f, 48.0f},
    {"Y",     &g_XbPad.y,     0.86f, 0.54f, 48.0f},
    {"RT",    &g_XbPad.rt,    0.92f, 0.36f, 44.0f},
    {"LT",    &g_XbPad.lt,    0.80f, 0.36f, 44.0f},
    {"START", &g_XbPad.start, 0.56f, 0.08f, 34.0f},
    {"BACK",  &g_XbPad.back,  0.44f, 0.08f, 34.0f}
};

// Call inside your SDL3 event loop
void HandleAndroidTouchSDL3(const SDL_Event& ev, float screenW, float screenH) {
    if (!g_ShowTouchPad) return;

    if (ev.type == SDL_EVENT_FINGER_DOWN) {
        float px = ev.tfinger.x * screenW;
        float py = ev.tfinger.y * screenH;
        SDL_FingerID fid = ev.tfinger.fingerID;

        for (auto& btn : g_TouchButtons) {
            float bx = btn.normX * screenW;
            float by = btn.normY * screenH;
            if (std::hypot(px - bx, py - by) <= btn.radius * 1.25f && btn.finger == 0) {
                btn.finger = fid;
                *btn.state = true;
                return;
            }
        }

        if (ev.tfinger.x < 0.45f && g_MoveFinger == 0) {
            g_MoveFinger = fid;
            g_MoveOrigin = ImVec2(px, py);
            g_MoveCurrent = ImVec2(px, py);
        } else if (ev.tfinger.x >= 0.45f && g_CamFinger == 0) {
            g_CamFinger = fid;
            g_CamLast = ImVec2(px, py);
        }
    }
    else if (ev.type == SDL_EVENT_FINGER_MOTION) {
        float px = ev.tfinger.x * screenW;
        float py = ev.tfinger.y * screenH;
        SDL_FingerID fid = ev.tfinger.fingerID;

        if (fid == g_MoveFinger) {
            g_MoveCurrent = ImVec2(px, py);
            float maxR = 110.0f;
            float dx = (g_MoveCurrent.x - g_MoveOrigin.x) / maxR;
            float dy = (g_MoveCurrent.y - g_MoveOrigin.y) / maxR;
            float len = std::hypot(dx, dy);
            if (len > 1.0f) { dx /= len; dy /= len; }

            g_XbPad.lx = static_cast<int16_t>(dx * 32767.0f);
            g_XbPad.ly = static_cast<int16_t>(-dy * 32767.0f);
        } else if (fid == g_CamFinger) {
            float sens = 450.0f;
            float dx = (px - g_CamLast.x) * sens;
            float dy = (py - g_CamLast.y) * sens;
            g_XbPad.rx = static_cast<int16_t>(std::fmax(-32767.0f, std::fmin(32767.0f, dx)));
            g_XbPad.ry = static_cast<int16_t>(std::fmax(-32767.0f, std::fmin(32767.0f, -dy)));
            g_CamLast = ImVec2(px, py);
        }
    }
    else if (ev.type == SDL_EVENT_FINGER_UP) {
        SDL_FingerID fid = ev.tfinger.fingerID;
        for (auto& btn : g_TouchButtons) {
            if (btn.finger == fid) {
                btn.finger = 0;
                *btn.state = false;
            }
        }
        if (fid == g_MoveFinger) {
            g_MoveFinger = 0;
            g_XbPad.lx = 0;
            g_XbPad.ly = 0;
        }
        if (fid == g_CamFinger) {
            g_CamFinger = 0;
            g_XbPad.rx = 0;
            g_XbPad.ry = 0;
        }
    }
}

// Call every frame before ImGui::Render()
void DrawAndroidXbGamepad() {
    if (!g_ShowTouchPad) return;

    ImGuiIO& io = ImGui::GetIO();
    float w = io.DisplaySize.x;
    float h = io.DisplaySize.y;
    ImDrawList* draw = ImGui::GetForegroundDrawList();

    for (const auto& btn : g_TouchButtons) {
        bool pressed = (btn.finger != 0);
        ImVec2 center(btn.normX * w, btn.normY * h);
        ImU32 fill = pressed ? IM_COL32(255, 255, 255, 130) : IM_COL32(30, 30, 30, 90);
        draw->AddCircleFilled(center, btn.radius, fill, 32);
        draw->AddCircle(center, btn.radius, IM_COL32(255, 255, 255, 160), 32, 2.5f);

        ImVec2 txt = ImGui::CalcTextSize(btn.label);
        draw->AddText(ImVec2(center.x - txt.x * 0.5f, center.y - txt.y * 0.5f),
                      IM_COL32(255, 255, 255, 230), btn.label);
    }

    if (g_MoveFinger != 0) {
        draw->AddCircle(g_MoveOrigin, 110.0f, IM_COL32(255, 255, 255, 120), 32, 3.0f);
        draw->AddCircleFilled(g_MoveCurrent, 45.0f, IM_COL32(255, 255, 255, 150), 24);
    }
}
