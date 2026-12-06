#pragma region ヘッダ
#include "help8.h"
#pragma endregion

#pragma region デバッグ関数定義
//真（0以外）ならば停止
bool break_point_true(bool b)
{
	if (b)
		return true;//ここにブレイクポイントをつける
	return false;
}

//偽（0）ならば停止
bool break_point_false(bool b)
{
	if (!b)
		return false;//ここにブレイクポイントをつける
	return true;
}
#pragma endregion


#pragma region ヘルプ関数定義
//RECTを移動する
void rect_move(RECT& rect, const VEC& pos)
{
	int w = rect.right - rect.left;
	int h = rect.bottom - rect.top;
	rect.left = pos.x;
	rect.top = pos.y;
	rect.right = pos.x + w;
	rect.bottom = pos.y + h;
}

//RECTを移動する(あたり判定)
void rect_move_2(RECT& rect, const VEC& pos)
{
	rect.left += pos.x;
	rect.top += pos.y;
	rect.right += pos.x;
	rect.bottom += pos.y;
}

//バウンド関数
void bound(float& val, float shou, float dai)
{
	if (val < shou) val = shou;
	else if (val > dai) val = dai;
}

//スワップ関数
void swap(int* nums, int i, int j)
{
	int& num_i = nums[i];
	int& num_j = nums[j];
	int num_i2 = num_i;//コピー
	num_i = num_j;
	num_j = num_i2;
}

//ベクトル長さ
float len(VEC& vec)
{
	return sqrt(vec.x*vec.x + vec.y*vec.y);
}

//ベクトル回転
void kaiten(VEC& vec, float theta)
{
	VEC v = vec;
	vec.x = cos(theta)*v.x - sin(theta)*v.y;
	vec.y = sin(theta)*v.x + cos(theta)*v.y;
}

//ベクトル回転(渦巻き弾用)
void kaiten2(VEC& vec, float theta)
{
	VEC v = vec;
	theta *= 2 * D3DX_PI;
	vec.x = cos(theta)*v.x - sin(theta)*v.y;
	vec.y = sin(theta)*v.x + cos(theta)*v.y;
}

//ベクトル内積
float naiseki(VEC& v1, VEC& v2)
{
	return v1.x*v2.x + v1.y*v2.y;
}
#pragma endregion
