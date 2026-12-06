#include "dx6.h"
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "d3dx9.lib")

LPDIRECTINPUTDEVICE8 INPUT_DEV = nullptr;
LPDIRECT3DDEVICE9 GRAPHIC_DEV = nullptr;
LPD3DXSPRITE SPRITE = nullptr;
D3DPRESENT_PARAMETERS GRAPHIC_PARAMETERS{};
namespace
{
    BYTE keys[KEY_SIZE]{};
    BYTE previousKeys[KEY_SIZE]{};
}
void input_init()
{
    // 初期化方式はテンプレートのDirectInput8を使用。親インターフェースは
    // CreateDevice後に解放できるため、以前のローカル所有ポインタの漏れを解消する。
    LPDIRECTINPUT8 input = nullptr;
    if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8, reinterpret_cast<void**>(&input), nullptr))) return;
    HRESULT result = input->CreateDevice(GUID_SysKeyboard, &INPUT_DEV, nullptr);
    input->Release();
    if (FAILED(result)) return;
    if (FAILED(INPUT_DEV->SetDataFormat(&c_dfDIKeyboard)) ||
        FAILED(INPUT_DEV->SetCooperativeLevel(h_WIN, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND)))
    { INPUT_DEV->Release(); INPUT_DEV = nullptr; return; }
    INPUT_DEV->Acquire(); // フォーカス復帰時にもkey_readで再取得する。
}
void key_read()
{
    memcpy(previousKeys, keys, sizeof(keys));
    if (!INPUT_DEV) { ZeroMemory(keys, sizeof(keys)); return; }
    if (FAILED(INPUT_DEV->GetDeviceState(sizeof(keys), keys)))
    {
        ZeroMemory(keys, sizeof(keys));
        if (SUCCEEDED(INPUT_DEV->Acquire())) INPUT_DEV->GetDeviceState(sizeof(keys), keys);
    }
}
bool key_on(BYTE key) { return (keys[key] & 0x80) != 0; }
bool key_touch(BYTE key) { return (keys[key] & 0x80) && !(previousKeys[key] & 0x80); }
void graphic_init()
{
    // Direct3D9 HAL + SOFTWARE_VERTEXPROCESSINGという元の初期化を維持。
    // 固定バックバッファにすることで、ウィンドウ拡大時に論理座標が変化しない。
    LPDIRECT3D9 graphic = Direct3DCreate9(D3D_SDK_VERSION);
    if (!graphic) return;
    GRAPHIC_PARAMETERS.Windowed = TRUE;
    // Presentでアスペクト比を保った転送先RECTを指定するためCOPYが必要。
    // Direct3D9の契約上、DISCARDのまま転送先RECTを渡すことはできない。
    GRAPHIC_PARAMETERS.SwapEffect = D3DSWAPEFFECT_COPY;
    GRAPHIC_PARAMETERS.BackBufferCount = 1;
    GRAPHIC_PARAMETERS.hDeviceWindow = h_WIN;
    GRAPHIC_PARAMETERS.BackBufferWidth = WIN_W;
    GRAPHIC_PARAMETERS.BackBufferHeight = WIN_H;
    GRAPHIC_PARAMETERS.BackBufferFormat = D3DFMT_UNKNOWN;
    GRAPHIC_PARAMETERS.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    HRESULT result = graphic->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, h_WIN,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING, &GRAPHIC_PARAMETERS, &GRAPHIC_DEV);
    graphic->Release();
    if (FAILED(result)) return;
    if (FAILED(D3DXCreateSprite(GRAPHIC_DEV, &SPRITE)))
    { GRAPHIC_DEV->Release(); GRAPHIC_DEV = nullptr; }
}
void device_clear()
{
    // Canvasのフォント・テクスチャが先に解放されることが呼び出し側の契約。
    if (INPUT_DEV) { INPUT_DEV->Unacquire(); INPUT_DEV->Release(); INPUT_DEV = nullptr; }
    if (SPRITE) { SPRITE->Release(); SPRITE = nullptr; }
    if (GRAPHIC_DEV) { GRAPHIC_DEV->Release(); GRAPHIC_DEV = nullptr; }
}
