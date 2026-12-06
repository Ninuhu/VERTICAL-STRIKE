#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define DIRECTINPUT_VERSION 0x0800
#include <d3dx9.h>
#include <dinput.h>
#define WIN_W 400
#define WIN_H 480
#define KEY_SIZE 256
#define STAGE_H 3180
#define SORA_H 1680
using TEX = LPDIRECT3DTEXTURE9;
using VEC = D3DXVECTOR2;
using VEC3 = D3DXVECTOR3;
using COLOR = D3DCOLOR;
extern HWND h_WIN;
extern bool finish;
// 既存テンプレートのDirectInput / Direct3D APIを維持する。
// デバイスの所有権はこの基盤にあり、終了時にdevice_clearで解放する。
extern LPDIRECTINPUTDEVICE8 INPUT_DEV;
extern LPDIRECT3DDEVICE9 GRAPHIC_DEV;
extern LPD3DXSPRITE SPRITE;
extern D3DPRESENT_PARAMETERS GRAPHIC_PARAMETERS;
void input_init();
void key_read();
bool key_on(BYTE key);
bool key_touch(BYTE key);
void graphic_init();
void device_clear();
