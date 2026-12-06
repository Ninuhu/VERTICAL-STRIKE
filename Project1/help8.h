#pragma once


#pragma region ヘッダ
#include "dx6.h"
#include <d3dx9.h>//WinAPI&DirectX用ヘッダ
#pragma endregion


#pragma region 外部公開
extern bool break_point_true(bool b);//真の時に停止
extern bool break_point_false(bool b);//偽の時に停止

extern void rect_move(RECT& rect, const VEC& pos);//RECTを移動する
extern void rect_move_2(RECT& rect, const VEC& pos);//RECTを移動する(あたり判定)
extern void bound(float& val, float shou, float dai);//バウンド関数
extern void swap(int* nums, int i, int j);//スワップ関数
extern float len(VEC& vec);//ベクトル長さ
extern void kaiten(VEC& vec, float theta);//ベクトル回転
extern void kaiten2(VEC& vec, float theta);//ベクトル回転(渦巻き弾用)
extern float naiseki(VEC& v1, VEC& v2);//ベクトル内積
#pragma endregion

