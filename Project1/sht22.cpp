#pragma region ヘッダ
#include "dx6.h"
#include "help8.h"
#include "sht1.h"
//c++ コンテナ
#include <string>//文字列
//名前空間
using namespace std;//標準名前空間
//マクロ定数
#define JIKIDAN_MAX 1000 
#define TEKIKIDAN_MAX 10000 
#pragma endregion


#pragma region 列挙体・構造体
//画像用列挙体 最初の3枚の画像の順番はサウンド列挙体に合わせる
enum GAZOU
{
	STAGE_GAZOU, SORA_GAZOU, 
	JIKI_GAZOU, JIKI_TAME_GAZOU, JIKI_TAME_MAX_GAZOU, 
	JIKIDAN_GAZOU, JIKIDAN_L_GAZOU, JIKIDAN_LL_GAZOU, 
	TEKIKI_GAZOU, TEKIKIDAN_GAZOU, 
	JIKI_HAKAI_GAZOU, JIKI_HAKAI_GAZOU_L, JIKI_HAKAI_GAZOU_LL, 
	TEKIKI_HAKAI_GAZOU, MOJI_GAZOU, GAGE_GAZOU, GAZOU_MAX
};

//サウンド列挙体
enum SOUND
{
	START_SOUND, GAMEOVER_SOUND, GAMECLEAR_SOUND,
	JIKIDAN_HIT_SOUND, DAN_HIT_SOUND, JIKI_HAKAI_SOUND, TEKIKI_HAKAI_SOUND, STAGE_SOUND,PLAY_SOUND,SOUND_MAX
};

//オブジェクトの状態
enum OBJ_STATE
{
	STATE_NASI, YUUDOU_DAN_STATE, DAN_HAKAI_STATE, JIKIDAN_HAKAI_STATE,
	JIKI_HAKAI_STATE, TEKIKI_HAKAI_STATE, MOJI_NASI, OBJ_STATE_MAX
};

//ゲームの状態
enum GAME_STATE
{
	MENU_STATE, STAGE_STATE, PLAY_STATE, PAUSE_STATE, GAMEOVER_STATE, GAMECLEAR_STATE, GAME_STATE_MAX
};

//オブジェクト用構造体
struct OBJ
{
	VEC pos;//位置(xy座標)
	VEC center;//画像中心(uv座標)
	GAZOU gazou;//画像
	RECT source;//ソース(uv座標)
	float dep;//深さ
	VEC vel;//速度
	int life;//ライフ
	OBJ_STATE state;//状態(デフォルトはSTATE_NASI)
	RECT atari;//あたり判定領域
	VEC scale;//スケール変換
};
#pragma endregion


#pragma region 物理定数定義
const COLOR WHITE = D3DCOLOR_XRGB(255, 255, 255);
const COLOR BLACK = D3DCOLOR_XRGB(0, 0, 0);
const float DEP_MIN = 0.000001;
int time = 0;
#pragma endregion


#pragma region 文字定数定義
const OBJ MOJI = { VEC(0, 0), VEC(256 / 16, 192 / 12), MOJI_GAZOU,{ 0, 0, 256 / 8, 192 / 6 }, 0.01, VEC(0, 0), 1, STATE_NASI,{ 0, 0, 0, 0 }, VEC(1, 1) };//文字初期化用
OBJ TITLE_MOJI[100];//メニュー用文字配列(タイトル文字)
OBJ SIJI_MOJI[100];//メニュー用文字配列(指示文字)
OBJ LEVEL_MOJI[100];//ステージ用文字配列(レベル文字)
OBJ READY_MOJI[100];//ステージ用文字配列(レディ文字)
OBJ PAUSE1_MOJI[100];//ポーズ1用文字配列(ポーズ文字)
OBJ PAUSE2_MOJI[100];//ポーズ2用文字配列(指示文字)
OBJ PAUSE3_MOJI[100];//ポーズ3用文字3配列(指示文字)
OBJ GAMEOVER1_MOJI[100];//ゲームオーバー用文字1配列(ゲームオーバー文字)
OBJ GAMEOVER2_MOJI[100];//ゲームオーバー用文字2配列(指示文字)
OBJ GAMECLEAR1_MOJI[100];//ゲームクリア用文字1配列(ゲームオーバー文字)
OBJ GAMECLEAR2_MOJI[100];//ゲームクリア用文字2配列(指示文字)
const int MOJI_NUM_X = 8;//文字数X
const string MOJI_TABLE = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ!?.,'/\" ";//文字テーブル
const float MOJI_KERNING = 1.1;//文字カーニング
#pragma endregion


#pragma region ロードデータ定義
const char* GAZOU_NAME[GAZOU_MAX] =
{
	"stage_400_3180.png", "sora_400_1680.png",
	"jiki_156_32.png", "jiki_tame_156_32.png", "jiki_tame_max_156_32.png",
	"greendan_9_14.png", "greendan_17_26.png", "greendan_31_48.png",
	"tekiki_96_128.png", "dan_100_80.png",
	"jiki_hakai_250_250.png", "jiki_hakai_500_500.png", "jiki_hakai_960_960.png",
	"tekiki_hakai_1280_1280.png", "moji_256_192_8_6.png", "gage_118_-2_110_52.png"
};//画像名
TEX GAZOUS[GAZOU_MAX];//画像
WCHAR SOUND_NAME[SOUND_MAX][100] =
{
	L"start.wav", L"end.wav", L"clear.wav",
	L"jikidan_hit.wav", L"dan_hit.wav", L"jiki_hakai.wav", L"tekiki_hakai.wav",L"stage.wav",L"play.wav",
};//サウンド名
IDirectMusicSegment8* MUSIC[SOUND_MAX];//サウンド
IDirectMusicPerformance8* PERFORM[SOUND_MAX];//サウンドパフォーマンス
IDirectMusicAudioPath8 * PATH[SOUND_MAX];//サウンドパス
#pragma endregion


#pragma region シューティング静的定義
//OBJ構造体：位置(xy座標)，画像中心(uv座標)，画像，ソース(uv座標)，深さ
OBJ HAIKEI = { VEC(WIN_W / 2, WIN_H / 2), VEC(WIN_W / 2, WIN_H / 2), STAGE_GAZOU,{ 0, 0, WIN_W, WIN_H }, 1 };//背景
OBJ haikei = HAIKEI;//スクロール用の背景
int scroll_y = STAGE_H - WIN_H;//背景スクロールy座標
int scroll_sp = -2;//背景スクロール速度
int sora_scroll_max = SORA_H - WIN_H;//1008追記

GAME_STATE game_state = MENU_STATE;//ゲーム状態
int stage_cnt = 0;//ステージカウンタ//1207追加
const OBJ GAGE = { VEC(0, 0), VEC(110 / 2, 52 / 2), GAGE_GAZOU, { 118, -2, 228, 50 }, 0.9, VEC(0, 0), 1, STATE_NASI, { 0, 0, 0, 0 }, VEC(0.3, 0.15) };//ゲージ初期化用

OBJ JIKI = { VEC(WIN_W / 2, WIN_H - 50), VEC(16, 16), JIKI_GAZOU,{ 64, 0, 64 + 32, 32 }, 0.2, VEC(0, 0), 10, STATE_NASI,{ -8, -8, 8, 8 } };//自機
OBJ jiki = JIKI;
const RECT JIKI_ATARI_RECT = { -8, -8, 8, 8 };//自機あたり判定領域
const RECT JIKI_ATARI_RECT_S = { -6, -8, 6, 8 };//自機あたり判定領域S
const RECT JIKI_ATARI_RECT_SS = { -4, -8, 4, 8 };//自機あたり判定領域SS
OBJ JIKIDANS[JIKIDAN_MAX];
int p_JIKIDANS[JIKIDAN_MAX];
int jikidan_max = 0;
const OBJ JIKIDAN = { VEC(0, 0), VEC(4.5, 7), JIKIDAN_GAZOU,{ 0, 0, 9, 14 }, 0.25, VEC(0, -4), 1,  STATE_NASI,{ -2, -4, 2, 0 } };//自機弾
const OBJ JIKIDAN_L = { VEC(0, 0), VEC(8.5, 13), JIKIDAN_L_GAZOU,{ 0, 0, 17, 26 }, 0.24, VEC(0, -6), 1, STATE_NASI,{ -4, -7, 4, 2 } };//自機弾L
const OBJ JIKIDAN_LL = { VEC(0, 0), VEC(15.5, 24), JIKIDAN_LL_GAZOU,{ 0, 0, 31, 48 }, 0.23, VEC(0, -8), 1, STATE_NASI,{ -8, -13, 8, 3 } };//自機弾LL
const OBJ JIKIDAN_HAKAI = { VEC(0, 0), VEC(25, 25), JIKI_HAKAI_GAZOU,{ 0, 200, 50, 250 }, 0.1, VEC(0, 0), 5 };//自機弾破壊
const OBJ JIKIDAN_HAKAI_L = { VEC(0, 0), VEC(50, 50), JIKI_HAKAI_GAZOU_L,{ 0, 400, 100, 500 }, 0.1, VEC(0, 0), 5 };//自機弾破壊L
const OBJ JIKIDAN_HAKAI_LL = { VEC(0, 0), VEC(96, 96), JIKI_HAKAI_GAZOU_LL,{ 0, 960 - 192, 192, 960 }, 0.1, VEC(0, 0), 5 };//自機弾破壊LL
const VEC JIKI_VEL = VEC(2, 1);//自機移動速度
int tame_power = 0;//自機が貯めるパワー
const int TAME_POWER_MIN = 30;//自機が貯めショットを打つための最小パワー
const int TAME_POWER_MAX = 120;//自機が貯めショットを打つための最大パワー
const OBJ JIKI_HAKAI = { VEC(0, 0), VEC(960 / 10, 960 / 10), JIKI_HAKAI_GAZOU_LL,{ 0, 0, 960 / 5, 960 / 5 }, 0.05, VEC(0, 0), 20, JIKI_HAKAI_STATE };//自機破壊RECT初期化用
OBJ jiki_life_gage = GAGE;//自機ライフゲージ
const VEC JIKI_LIFE_GAGE_OFFSET = VEC(0, 20);//自機ライフゲージオフセット

OBJ TEKIKI = { VEC(WIN_W / 2, 100), VEC(48, 64), TEKIKI_GAZOU,{ 0, 0, 96, 128 }, 0.5, VEC(0, 0), 100,  STATE_NASI,{ -30, -25, 30, 45 } };//敵機
OBJ tekiki = TEKIKI;
OBJ DANS[TEKIKIDAN_MAX];
int p_DANS[TEKIKIDAN_MAX];//生きている敵機弾
int dan_max = 0;
const OBJ DAN = { VEC(0, 0), VEC(9.5, 9.5), TEKIKIDAN_GAZOU,{ 59, 0, 78, 19 }, 0.15, VEC(0, 4), 1, STATE_NASI,{ -5, -5, 5, 5 } };
const RECT DAN_HAKAI_RECT_1 = { 79, 0, 98, 19 };
const RECT DAN_HAKAI_RECT_2 = { 0, 20, 19, 39 };
const float YUUDOUDAN_KAITEN_MAX = 0.01;
const float NWAYDAN_KAKUDO = 0.2;//nway弾の間隔角度
const float NWAYDAN_N = 11;//nway弾の弾数
float shot_kaku = 0;//ショットの角度
const float UZUMAKIDAN_KAKU_VEL = 0.05;//渦巻き弾の回転角速度
const float UZUMAKIDAN_VEL = 2;//渦巻き弾の速度
const int UZUMAKIDAN_NUM = 5;//渦巻き弾の発射口の数
const int UZUMAKIDAN_TIMING = 5;//渦巻き弾の発射タイミング
const VEC TEKIKI_SHOT_SHOUMEN = VEC(0, 70);//敵機の正面発射口
const VEC TEKIKI_SHOT_R = VEC(25, 15);//敵機の右サイド発射口
const VEC TEKIKI_SHOT_L = VEC(-25, 15);//敵機の左サイド発射口
const OBJ TEKIKI_HAKAI = { VEC(0, 0), VEC(1280 / 8, 1280 / 8), TEKIKI_HAKAI_GAZOU,{ 0,  0, 1280 / 4, 1280 / 4 }, 0.03, VEC(0, 0), 4 * 4, TEKIKI_HAKAI_STATE };//自機破壊RECT初期化用//敵機破壊初期化用
OBJ tekiki_life_gage = GAGE;//敵機ライフゲージ
const VEC TEKIKI_LIFE_GAGE_OFFSET = VEC(0, -60);//敵機ライフゲージオフセット
#pragma endregion


#pragma region 関数宣言
void gazou_load();//画像のロード
void sound_load();//サウンドのロード
void obj_draw(OBJ& obj);//オブジェクトの描画
void scroll();//背景のスクロール
void jiki_control();//自機制御
void jiki_shot();//自機ショット
void jikidan_move(OBJ& dan);//自機弾移動
void jikidan_atari(OBJ& dan);//自機弾当たり判定
void jikidan_kill(int i);//自機弾消滅
void tekiki_move();//敵機移動
void tekiki_shot();//敵機ショット
void dan_make(VEC pos, VEC vel, OBJ_STATE state);//弾生成(位置，速度，状態)
void dan_make(VEC pos, float kaku, float speed, OBJ_STATE state);//弾生成（位置，角度，スピード，状態）
void dan_move(OBJ& dan);//敵機弾移動
void dan_kill(int i);//敵機弾消滅
void dan_atari(OBJ& dan);//敵機弾当たり判定
bool hit(OBJ A, OBJ B);//ヒット関数
void gage_update(OBJ& gage, VEC& pos, float rate);//ゲージ更新
void moji_update(OBJ* MOJIS, const char* text, const VEC& pos, const VEC& scale);//文字更新
void menu_update();//メニュー状態での更新関数
void stage_update();//ステージ状態での更新関数
void pause_update();//ポーズ状態での更新関数
void play_update();//ゲームプレイ状態での更新関数
void gameover_update();//ゲームオーバー状態での更新関数
void gameclear_update();//ゲームクリア状態での更新関数
void menu_draw();//メニュー状態での描画関数
void stage_draw();//ステージ状態での描画関数
void pause_draw();//ポーズ状態での描画関数
void play_draw();//ゲームプレイ状態での描画関数
void gameover_draw();//ゲームオーバー状態での描画関数
void gameclear_draw();//ゲームクリア状態での描画関数
void game_judge();//ゲームオーバー判定
void sound_perform(SOUND sound);//サウンドを鳴らす
void music_perform(SOUND sound);//楽曲を鳴らす
void music_stop(SOUND sound);//楽曲を止める
#pragma endregion


#pragma region ゲームループ関数定義
//初期化
void initialize()
{
	input_init();//DirectX入力デバイスの初期化
	graphic_init();//DirectXグラフィックデバイスの初期化

	gazou_load();//画像のロード
	sound_load();//サウンドのロード

	//配列の初期化
	for (int i = 0; i < JIKIDAN_MAX; i++)
	{
		p_JIKIDANS[i] = i;
	}
	for (int i = 0; i < TEKIKIDAN_MAX; i++)
	{
		p_DANS[i] = i;
	}

	//表示文字の作成
	moji_update(TITLE_MOJI, "SHOOTING", VEC(70, 100), VEC(1, 0.5));//SHOOTING
	moji_update(SIJI_MOJI, "PRESS Z KEY", VEC(30, 300), VEC(1, 0.5));//PRESS Z KEY
	moji_update(LEVEL_MOJI, "LEVEL 01", VEC(70, 100), VEC(1, 0.5));//LEVEL 01
	moji_update(READY_MOJI, "READY", VEC(70, 300), VEC(1, 0.5));//READY
	moji_update(PAUSE1_MOJI, "PAUSE", VEC(120, 100), VEC(1, 0.5));//PAUSE
	moji_update(PAUSE2_MOJI, "PRESS P BACK", VEC(80, 250), VEC(0.5, 0.5));//PRESS P BACK
	moji_update(PAUSE3_MOJI, "PRESS X GAME OVER", VEC(80, 400), VEC(0.5, 0.5));//PRESS X GAME OVER
	moji_update(GAMEOVER1_MOJI, "GAME OVER", VEC(60, 100), VEC(1, 0.5));//GAMEOVER
	moji_update(GAMEOVER2_MOJI, "PRESS Z KEY", VEC(30, 300), VEC(1, 0.5));//PRESS Z KEY
	moji_update(GAMECLEAR1_MOJI, "GAME CLEAR", VEC(50, 100), VEC(1, 0.5));//GAME_CLEAR
	moji_update(GAMECLEAR2_MOJI, "PRESS Z KEY", VEC(30, 300), VEC(1, 0.5));//PRESS Z KEY

	music_perform(STAGE_SOUND);
}

//更新
void update()
{
	switch (game_state)
	{
	case PLAY_STATE: play_update(); game_judge(); break;
	case MENU_STATE: menu_update(); break;
	case STAGE_STATE: stage_update(); break;
	case PAUSE_STATE: pause_update(); break;
	case GAMEOVER_STATE: gameover_update(); break;
	case GAMECLEAR_STATE: gameclear_update(); break;
	}
}

//描画
void draw()
{
	GRAPHIC_DEV->Clear(0, NULL, D3DCLEAR_TARGET, BLACK, 1, 0);//シーンはBLACKでクリア

	GRAPHIC_DEV->BeginScene();//シーンの描画開始
	SPRITE->Begin(D3DXSPRITE_ALPHABLEND | D3DXSPRITE_SORT_DEPTH_FRONTTOBACK);//スプライトの描画開始

	switch (game_state)
	{
	case PLAY_STATE: play_draw(); break;
	case MENU_STATE: menu_draw(); break;
	case STAGE_STATE: stage_draw(); break;
	case PAUSE_STATE: pause_draw(); break;
	case GAMEOVER_STATE: gameover_draw(); break;
	case GAMECLEAR_STATE: gameclear_draw(); break;
	}

	SPRITE->End();//スプライトの描画終了
	GRAPHIC_DEV->EndScene();//シーンの描画終了

	GRAPHIC_DEV->Present(NULL, NULL, NULL, NULL);//シーンの表示
}

//片づけ
void clear()
{
	INPUT_DEV->Release();
	GRAPHIC_DEV->Release();
	SPRITE->Release();

	INPUT_DEV = NULL;
	GRAPHIC_DEV = NULL;
	SPRITE = NULL;
}
#pragma endregion


#pragma region ロード関数定義
//画像のロード
void gazou_load()
{
	HRESULT hr;
	for (int i = 0; i < GAZOU_MAX; i++)
	{
		hr = D3DXCreateTextureFromFile(GRAPHIC_DEV, GAZOU_NAME[i], &GAZOUS[i]);
		break_point_false(SUCCEEDED(hr));
	}
}

//サウンドのロード
void sound_load()
{
	HRESULT hr;//(DirectXのエラー情報)

	CoInitializeEx(NULL, COINIT_MULTITHREADED);//COM初期化

	//DirectMusicローダー作成
	hr = CoCreateInstance(CLSID_DirectMusicLoader, NULL, CLSCTX_INPROC, IID_IDirectMusicLoader8, (void**)&MUSIC_LOAD);
	break_point_false(SUCCEEDED(hr));

	//サウンドロード
	for (int i = 0; i < SOUND_MAX; i++)
	{
		//初期化
		MUSIC[i] = NULL;
		PERFORM[i] = NULL;
		PATH[i] = NULL;

		//サウンド作成
		hr = CoCreateInstance(CLSID_DirectMusicPerformance, NULL, CLSCTX_INPROC, IID_IDirectMusicPerformance8, (void**)&PERFORM[i]);
		break_point_false(SUCCEEDED(hr));

		//パフォーマンス初期化
		hr = PERFORM[i]->InitAudio(NULL, NULL, NULL, DMUS_APATH_SHARED_STEREOPLUSREVERB, 64, DMUS_AUDIOF_ALL, NULL);
		break_point_false(SUCCEEDED(hr));

		//サウンドロード
		hr = MUSIC_LOAD->LoadObjectFromFile(CLSID_DirectMusicSegment, IID_IDirectMusicSegment8,	SOUND_NAME[i], (LPVOID*)&MUSIC[i]);

		//パフォーマンスのダウンロード
		hr = MUSIC[i]->Download(PERFORM[i]);
		break_point_false(SUCCEEDED(hr));

		//パスの作成
		IUnknown *pathconfig;
		hr = MUSIC[i]->GetAudioPathConfig(&pathconfig);
		if(SUCCEEDED(hr))
		{ 
			hr = PERFORM[i]->CreateAudioPath(pathconfig, TRUE, &PATH[i]);
			break_point_false(SUCCEEDED(hr));
		}
		

	}
}
#pragma endregion


#pragma region 描画関数定義
//オブジェクトの描画
void obj_draw(OBJ& obj)
{
	//スケール変換する(原点(0,0)で拡大縮小回転してから移動する）
	VEC scale;

	if (obj.scale == VEC(0, 0)) scale = VEC(1, 1);
	else                        scale = obj.scale;

	D3DXMATRIX mat;
	D3DXMatrixTransformation2D(&mat, NULL, NULL, &scale, NULL, NULL, &obj.pos);
	SPRITE->SetTransform(&mat);

	//画像中心，画像位置
	VEC3 gazou_center = VEC3(obj.center.x, obj.center.y, 0);
	VEC3 gazou_pos = VEC3(0, 0, obj.dep);

	//(画像，ソース，画像中心，画像位置，無色)で画像を描画する
	SPRITE->Draw(GAZOUS[obj.gazou], &obj.source, &gazou_center, &gazou_pos, WHITE);
}

//背景のスクロール
void scroll()
{
	//int sora_scroll_max = SORA_H - WIN_H;//1008変更

	scroll_y += scroll_sp;
	
	if (scroll_y < 0)
	{
		haikei.gazou = SORA_GAZOU;
		scroll_y = sora_scroll_max;
	}
	
	rect_move(haikei.source, VEC(0, scroll_y));
}

//サウンドを鳴らす
void sound_perform(SOUND sound)
{
	//ループ回数0に設定
	MUSIC[sound]->SetRepeats(0);
	//パフォーマンスする
	PERFORM[sound]->PlaySegmentEx(MUSIC[sound], NULL, NULL, 0, 0, NULL, NULL, NULL);
}

//音楽を鳴らす
void music_perform(SOUND sound)
{
	
	//ループ回数-1(無限ループ）に設定
	MUSIC[sound]->SetRepeats(-1);
	//パフォーマンスする
	PERFORM[sound]->PlaySegmentEx(MUSIC[sound], NULL, NULL, 0, 0, NULL, NULL, NULL);
}

//音楽を止める
void music_stop(SOUND sound)
{
	//パフォーマンスする
	PERFORM[sound]->StopEx(MUSIC[sound], 0, 0);
}
#pragma endregion


#pragma region 更新関数定義
//自機制御
void jiki_control()
{
	//自機破壊のアニメーション
	if (jiki.state == JIKI_HAKAI_STATE & jiki.life > 0 & time % 2 == 0)
	{
		int& life = jiki.life;
		life--;
		jiki.source = JIKI_HAKAI.source;
		rect_move(jiki.source, VEC(jiki.center.x * 2 * ((19 - life) % 5), jiki.center.y * 2 * ((19 - life) / 5)));
		return;
	}

	jiki.source = JIKI.source;//自機アニメーションデフォルト設定

	bool left = key_on(DIK_LEFT);
	bool right = key_on(DIK_RIGHT);
	bool up = key_on(DIK_UP);
	bool down = key_on(DIK_DOWN);

	if (!(left | right | up | down)) return;

	if (left)       jiki.pos.x += -JIKI_VEL.x;
	else if (right) jiki.pos.x += JIKI_VEL.x;

	if (up)        jiki.pos.y += -JIKI_VEL.y;
	else if (down) jiki.pos.y += JIKI_VEL.y;

	bound(jiki.pos.x, 0, WIN_W);
	bound(jiki.pos.y, 0, WIN_H);

	int anime;

	if (left)       anime = 1;
	else if (right) anime = 3;
	else            anime = 2;

	anime *= 32;
	rect_move(jiki.source, VEC(anime, 0));

	if (left | right) jiki.atari = JIKI_ATARI_RECT_S;
	else              jiki.atari = JIKI_ATARI_RECT;
}

//自機ショット
void jiki_shot()
{
	if (jiki.state == JIKI_HAKAI_STATE | jiki.life <= 0) return;

	bool shot = key_touch(DIK_Z);
	bool rensha = key_on(DIK_R) & key_on(DIK_Z) & time % 2 == 0;
	bool tame = key_on(DIK_T);

	jiki.gazou = JIKI_GAZOU;

	if (!(shot | rensha | tame)) return;

	//パワー貯め中
	if (tame & key_on(DIK_Z))
	{
		tame_power++;
		if (tame_power >= TAME_POWER_MAX) jiki.gazou = JIKI_TAME_MAX_GAZOU;
		else if (tame_power >= TAME_POWER_MIN) jiki.gazou = JIKI_TAME_GAZOU;
		return;
	}

	//パワー不足
	if (tame & !key_on(DIK_Z) & tame_power < TAME_POWER_MIN)
	{
		tame_power = 0; return;
	}

	break_point_false(0 <= jikidan_max & jikidan_max < JIKIDAN_MAX - 1);

	//弾発射
	int index = p_JIKIDANS[jikidan_max];
	OBJ& dan = JIKIDANS[index];

	//弾のタイプ
	dan = JIKIDAN;
	if (tame & !key_on(DIK_Z))
	{
		if (tame_power >= TAME_POWER_MAX) dan = JIKIDAN_LL;
		else                              dan = JIKIDAN_L;
		tame_power = 0;
	}

	dan.pos = jiki.pos;
	dan.pos += VEC(0, -8);
	dan.dep += time * DEP_MIN;

	jikidan_max++;
}

//自機弾移動
void jikidan_move(OBJ& dan)
{
	//弾破壊のアニメーション
	if (dan.state == JIKIDAN_HAKAI_STATE & dan.life > 0 & time % 2 == 0)
	{
		dan.life--;
		rect_move(dan.source, VEC(dan.center.x * 2 * (5 - dan.life), 0));
		return;
	}

	dan.pos += dan.vel;
}

//自機弾当たり判定
void jikidan_atari(OBJ& dan)
{
	//弾または敵機がすでに破壊されていたらreturn
	if (dan.state == JIKIDAN_HAKAI_STATE | tekiki.state == TEKIKI_HAKAI_STATE) return;

	//敵機破壊
	if (tekiki.life < 0)
	{
		VEC pos = tekiki.pos;

		tekiki = TEKIKI_HAKAI;
		tekiki.pos = pos;

		sound_perform(TEKIKI_HAKAI_SOUND);//敵機破壊サウンド

		return;
	}

	//敵機と当たり判定
	if (hit(dan, tekiki))
	{
		VEC pos = dan.pos;

		if (dan.gazou == JIKIDAN_LL_GAZOU)     dan = JIKIDAN_HAKAI_LL;
		else if (dan.gazou == JIKIDAN_L_GAZOU) dan = JIKIDAN_HAKAI_L;
		else                                   dan = JIKIDAN_HAKAI;

		dan.pos = pos;
		dan.life = 5;
		dan.dep = 0.12;
		dan.state = JIKIDAN_HAKAI_STATE;

		tekiki.life--;//敵機ライフ減少

		sound_perform(JIKIDAN_HIT_SOUND);//自機弾ヒットサウンド
	}
}

//自機弾消滅
void jikidan_kill(int i)
{
	//弾は画面から出るか，ライフが尽きたら死ぬ．
	OBJ& dan = JIKIDANS[p_JIKIDANS[i]];

	if (0 <= dan.pos.x & dan.pos.x < WIN_W & 0 <= dan.pos.y & dan.pos.y < WIN_H & dan.life > 0) return;
	if (i < jikidan_max - 1) swap(p_JIKIDANS, i, jikidan_max - 1);
	jikidan_max--;

	break_point_true(jikidan_max < 0);
}

//敵機移動
void tekiki_move()
{
	//敵機破壊のアニメーション
	if (tekiki.state == TEKIKI_HAKAI_STATE & tekiki.life > 0 & time % 2 == 0)
	{
		int& life = tekiki.life;
		life--;
		tekiki.source = TEKIKI_HAKAI.source;
		rect_move(tekiki.source, VEC(tekiki.center.x * 2 * ((15 - life) % 4), tekiki.center.y * 2 * ((15 - life) / 4)));
		return;
	}
}

//敵機ショット
void tekiki_shot()
{
	if (tekiki.state == TEKIKI_HAKAI_STATE | tekiki.life <= 0) return;

	bool neraiuti = key_on(DIK_N) & time % 10 == 0;

	bool yuudou = key_on(DIK_Y) & time % 10 == 0;

	bool nway = key_on(DIK_W) & time % 10 == 0;

	bool uzumaki = key_on(DIK_U) & time % UZUMAKIDAN_TIMING == 0;

	bool uzumaki_many = key_on(DIK_M) & time % UZUMAKIDAN_TIMING == 0;

	if (!(neraiuti | yuudou | nway | uzumaki | uzumaki_many)) return;

	break_point_false(0 <= dan_max & dan_max < TEKIKIDAN_MAX - 1);

	//弾の位置と状態と登録
	VEC pos = tekiki.pos;
	VEC vel = VEC(0, 1);
	VEC pos2 = pos;
	VEC vel2 = vel;
	VEC pos3 = pos;

	//狙い撃ち，誘導，n-way弾は自機の方角に照準を合わせる
	if (neraiuti | yuudou | nway)
	{
		//正面発射口
		pos += TEKIKI_SHOT_SHOUMEN;
		vel = jiki.pos - pos;
		vel /= len(vel);
		vel *= DAN.vel.y;
		if (yuudou)	dan_make(pos, vel, YUUDOU_DAN_STATE);
		else        dan_make(pos, vel, STATE_NASI);
	}

	//nway弾はn発同時撃ち
	if (nway)
	{
		int half = (NWAYDAN_N - 1) / 2;
		for (int i = -half; i <= half; i++)
		{
			if (i == 0) continue;//中心弾はすでに撃った

			pos2 = pos;
			vel2 = vel;//中心弾の速度
			kaiten(vel2, NWAYDAN_KAKUDO * i);
			dan_make(pos2, vel2, STATE_NASI);
		}
	}

	//渦巻き弾　左右サイドから撃つ
	if (uzumaki)
	{
		//発射角を回す
		shot_kaku += UZUMAKIDAN_KAKU_VEL;
		shot_kaku -= floor(shot_kaku);//整数部分切り捨て

		//右サイド発射
		pos2 += TEKIKI_SHOT_R;
		dan_make(pos2, shot_kaku, UZUMAKIDAN_VEL, STATE_NASI);

		//左サイドからも撃つ
		pos3 += TEKIKI_SHOT_L;
		dan_make(pos3, -shot_kaku, UZUMAKIDAN_VEL, STATE_NASI);
	}

	//多方向渦巻き弾　左右サイドから撃つ
	if (uzumaki_many)
	{
		//発射角を回す
		shot_kaku += UZUMAKIDAN_KAKU_VEL;
		shot_kaku -= floor(shot_kaku);//整数部分切り捨て

		//右サイド発射
		pos2 += TEKIKI_SHOT_R;
		for (int i = 0; i < UZUMAKIDAN_NUM; i++)
		{
			dan_make(pos2, shot_kaku + (float)i / UZUMAKIDAN_NUM, UZUMAKIDAN_VEL, STATE_NASI);
		}

		//左サイドからも撃つ
		pos3 += TEKIKI_SHOT_L;
		for (int i = 0; i < UZUMAKIDAN_NUM; i++)
		{
			dan_make(pos3, -(shot_kaku + (float)i / UZUMAKIDAN_NUM), UZUMAKIDAN_VEL, STATE_NASI);
		}
	}
}

//弾生成（位置，速度，状態）
void dan_make(VEC pos, VEC vel, OBJ_STATE state)
{
	//弾発射
	int index = p_DANS[dan_max];
	OBJ& dan = DANS[index];

	//弾の位置と速度と状態と深さ
	dan = DAN;
	dan.pos = pos;
	dan.vel = vel;
	dan.state = state;
	dan.dep += time * DEP_MIN;

	//弾登録
	p_DANS[dan_max] = index;
	dan_max++;
}

//弾生成（位置，角度，スピード，状態）
void dan_make(VEC pos, float kaku, float speed, OBJ_STATE state)
{
	VEC vel = VEC(0, speed);
	kaiten2(vel, kaku);//1=360度の単位で回転
	dan_make(pos, vel, state);//弾発射
}

//敵機弾移動
void dan_move(OBJ& dan)
{
	//敵機弾破壊のアニメーション
	if (dan.state == DAN_HAKAI_STATE)
	{
		if (dan.life == 2 & time % 4 == 0)
		{
			dan.life = 1; dan.source = DAN_HAKAI_RECT_1;
		}
		else if (dan.life == 1 & time % 4 == 0)
		{
			dan.life = 0;
		}
		return;
	}

	//誘導弾の速度変化
	if (dan.state == YUUDOU_DAN_STATE)
	{
		VEC& vel = dan.vel;//弾速度

		//自機方向速度
		VEC dir = jiki.pos - dan.pos;
		dir /= len(dir);
		dir *= len(vel);

		//旋回角度上限の速度
		VEC r_max = vel;
		kaiten(r_max, -YUUDOUDAN_KAITEN_MAX);
		VEC l_max = vel;
		kaiten(l_max, YUUDOUDAN_KAITEN_MAX);

		if (naiseki(vel, r_max) < naiseki(vel, dir))        vel = dir;
		else if (naiseki(dir, r_max) < naiseki(dir, l_max)) vel = l_max;
		else                                                vel = r_max;
	}

	dan.pos += dan.vel;
}

//敵機弾消滅
void dan_kill(int i)
{
	//敵機弾は画面から出るか，ライフが尽きたら死ぬ．
	OBJ& dan = DANS[p_DANS[i]];

	if (0 <= dan.pos.x && dan.pos.x < WIN_W && 0 <= dan.pos.y && dan.pos.y < WIN_H & dan.life > 0) return;
	if (i < dan_max - 1) swap(p_DANS, i, dan_max - 1);
	dan_max--;

	break_point_true(dan_max < 0);
}

//敵機弾当たり判定
void dan_atari(OBJ& dan)
{
	//敵機弾または自機がすでに破壊されていたらreturn
	if (dan.state == DAN_HAKAI_STATE | jiki.state == JIKI_HAKAI_STATE) return;

	//自機破壊
	if (jiki.life <= 0)
	{
		VEC pos = jiki.pos;

		jiki = JIKI_HAKAI;
		jiki.pos = pos;
		jiki.state = JIKI_HAKAI_STATE;

		sound_perform(JIKI_HAKAI_SOUND);//自機破壊サウンド

		return;
	}

	//自機との当たり判定
	if (hit(dan, jiki))
	{
		dan.life = 2;
		dan.source = DAN_HAKAI_RECT_2;
		dan.vel = VEC(0, 0);
		dan.dep = 0.1;
		dan.state = DAN_HAKAI_STATE;

		jiki.life--;//自機ライフ減少
				
		sound_perform(DAN_HIT_SOUND);//敵機弾ヒットサウンド
	}
}

//ヒット関数
bool hit(OBJ A, OBJ B)
{
	RECT A_r = A.atari;
	RECT B_r = B.atari;
	rect_move_2(A_r, A.pos);
	rect_move_2(B_r, B.pos);

	return !(A_r.right < B_r.left | B_r.right < A_r.left | A_r.bottom < B_r.top | B_r.bottom < A_r.top);
}

//ゲージ更新関数
void gage_update(OBJ& gage, VEC& pos, float rate)
{
	if (rate == 1) rate = 0.999;

	break_point_false(0 <= rate & rate <= 1);
	float h = GAGE.center.y * 2;
	gage.pos = pos;
	gage.scale.x = GAGE.scale.x * rate;
	gage.source = GAGE.source;
	rect_move_2(gage.source, VEC(0, (3 - (int)(4 * rate)) * h));
}

//文字更新関数
void moji_update(OBJ* MOJIS, const char* text, const VEC& pos, const VEC& scale)
{
	int w = MOJI.center.x *2;//画像上での文字の幅
	int h = MOJI.center.y *2;//画像上での文字の高さ
	float x = w * MOJI_KERNING * scale.x;//描画するときの文字の幅

	int i = 0;
	while (text[i] != '\0')
	{
		break_point_true(i >= 100);

		const char c = text[i];

		//ascii番号から画像文字番号に変換
		const int n = MOJI_TABLE.find_first_of(c);
		break_point_true(n == string::npos);

		//文字オブジェクトを作成
		OBJ& moji = MOJIS[i];
		moji = MOJI;
		rect_move_2(moji.source, VEC((n % MOJI_NUM_X) * w, (n / MOJI_NUM_X) * h));
		moji.pos = pos;
		moji.pos += VEC(x * i, 0);
		moji.scale = scale;

		i++;
	}

	MOJIS[i].state = MOJI_NASI;//最後の文字はMOJI_NASI状態
}
#pragma endregion


#pragma region メニュー関数定義
//ゲームプレイ状態での更新関数
void play_update()
{
	key_read();

	if (key_on(DIK_ESCAPE))
	{
		finish = true;
	}

	if (key_touch(DIK_P)) 
	{
		game_state = PAUSE_STATE; 
		music_stop(PLAY_SOUND);
		music_perform(STAGE_SOUND);
	}

	scroll();//画面をスクロールする(高速スクロール用)

	jiki_control();//自機制御
	jiki_shot();//自機ショット

	for (int i = 0; i < jikidan_max; i++)//自機弾の移動・当たり判定
	{
		OBJ& dan = JIKIDANS[p_JIKIDANS[i]];

		jikidan_move(dan);//移動
		jikidan_atari(dan);//当たり判定
	}

	for (int i = 0; i < jikidan_max; i++)
	{
		jikidan_kill(i);//自機弾の消滅
	}

	tekiki_move();//敵機移動
	tekiki_shot();//敵機ショット

	for (int i = 0; i < dan_max; i++)//敵機弾の移動・当たり判定
	{
		OBJ& dan = DANS[p_DANS[i]];

		dan_move(dan);//移動
		dan_atari(dan);//当たり判定
	}

	for (int i = 0; i < dan_max; i++)
	{
		dan_kill(i);//敵機弾の消滅
	}

	//ゲージ更新
	VEC pos = JIKI_LIFE_GAGE_OFFSET;
	pos += jiki.pos;
	float rate = jiki.life / (float)JIKI.life;
	gage_update(jiki_life_gage, pos, rate);
	pos = TEKIKI_LIFE_GAGE_OFFSET;
	pos += tekiki.pos;
	rate = tekiki.life / (float)TEKIKI.life;
	gage_update(tekiki_life_gage, pos, rate);

	time++;//時間を進める
}

//メニュー状態での更新関数
void menu_update() 
{
	key_read();

	if (key_touch(DIK_Z))
	{
		game_state = STAGE_STATE;
		sound_perform(START_SOUND);
	}
}

//ステージ状態での更新関数
void stage_update() 
{
	stage_cnt++;
	if (stage_cnt < 60) return;
	stage_cnt = 0;
	game_state = PLAY_STATE;

	music_stop(STAGE_SOUND);
	music_perform(PLAY_SOUND);
}

//ポーズ状態での更新関数
void pause_update() 
{
	key_read();

	if (key_touch(DIK_P))
	{
		game_state = PLAY_STATE;
		music_stop(STAGE_SOUND);
		music_perform(PLAY_SOUND);
	}
	if (key_touch(DIK_X))
	{
		game_state = GAMEOVER_STATE;
		sound_perform(GAMEOVER_SOUND);
	}
}

//ゲームオーバー状態での更新関数
void gameover_update()
{
	key_read();

	if (key_touch(DIK_Z))
	{
		jiki = JIKI;//自機を復活させる

		//画面上に残っている自機弾と敵機弾を消す
		jikidan_max = 0;
		dan_max = 0;

		scroll_y = STAGE_H - WIN_H;//スクロール用の背景を初期位置に戻す

		game_state = MENU_STATE;//メニュー状態に移動
		music_stop(PLAY_SOUND);
		music_perform(STAGE_SOUND);
	}
}

//ゲームクリア状態での更新関数
void gameclear_update()
{
	key_read();

	if (key_touch(DIK_Z))
	{
		tekiki = TEKIKI;//敵機を復活させる

		//画面上に残っている自機弾と敵機弾を消す
		jikidan_max = 0;
		dan_max = 0;

		scroll_y = STAGE_H - WIN_H;//スクロール用の背景を初期位置に戻す

		game_state = MENU_STATE;//メニュー状態に移動
		music_stop(PLAY_SOUND);
		music_perform(STAGE_SOUND);
	}
}

//ゲームプレイ状態での描画関数
void play_draw()
{
	obj_draw(haikei);//背景の描画

	if (jiki.life > 0) obj_draw(jiki);//自機の描画

	for (int i = 0; i < jikidan_max; i++)
	{
		obj_draw(JIKIDANS[p_JIKIDANS[i]]);//自機弾の描画
	}

	if (tekiki.life > 0) obj_draw(tekiki);//敵機の描画

	for (int i = 0; i < dan_max; i++)
	{
		obj_draw(DANS[p_DANS[i]]);//敵機弾の描画
	}

	//ゲージの描画
	obj_draw(jiki_life_gage);//自機ライフゲージ
	obj_draw(tekiki_life_gage);//敵機ライフゲージ
}

//メニュー状態での描画関数
void menu_draw()
{
	for (int i = 0; i < 100; i++)
	{
		OBJ title_moji = TITLE_MOJI[i];
		if (title_moji.state == MOJI_NASI) break;
		obj_draw(title_moji);
	}
	for (int i = 0; i < 100; i++)
	{
		OBJ siji_moji = SIJI_MOJI[i];
		if (siji_moji.state == MOJI_NASI) break;
		obj_draw(siji_moji);
	}
}

//ステージ状態での描画関数
void stage_draw()
{
	for (int i = 0; i < 100; i++)
	{
		OBJ level_moji = LEVEL_MOJI[i];
		if (level_moji.state == MOJI_NASI) break;
		obj_draw(level_moji);
	}
	for (int i = 0; i < 100; i++)
	{
		OBJ ready_moji = READY_MOJI[i];
		if (ready_moji.state == MOJI_NASI) break;
		obj_draw(ready_moji);
	}
}

//ポーズ状態での描画関数
void pause_draw()
{
	for (int i = 0; i < 100; i++)
	{
		OBJ pause1_moji = PAUSE1_MOJI[i];
		if (pause1_moji.state == MOJI_NASI) break;
		obj_draw(pause1_moji);
	}
	for (int i = 0; i < 100; i++)
	{
		OBJ pause2_moji = PAUSE2_MOJI[i];
		if (pause2_moji.state == MOJI_NASI) break;
		obj_draw(pause2_moji);
	}
	for (int i = 0; i < 100; i++)
	{
		OBJ pause3_moji = PAUSE3_MOJI[i];
		if (pause3_moji.state == MOJI_NASI) break;
		obj_draw(pause3_moji);
	}
}

//ゲームオーバー状態での描画関数
void gameover_draw()
{
	for (int i = 0; i < 100; i++)
	{
		OBJ gameover1_moji = GAMEOVER1_MOJI[i];
		if (gameover1_moji.state == MOJI_NASI) break;
		obj_draw(gameover1_moji);
	}
	for (int i = 0; i < 100; i++)
	{
		OBJ gameover2_moji = GAMEOVER2_MOJI[i];
		if (gameover2_moji.state == MOJI_NASI) break;
		obj_draw(gameover2_moji);
	}
}

//ゲームクリア状態での描画関数
void gameclear_draw()
{
	for (int i = 0; i < 100; i++)
	{
		OBJ gameclear1_moji = GAMECLEAR1_MOJI[i];
		if (gameclear1_moji.state == MOJI_NASI) break;
		obj_draw(gameclear1_moji);
	}
	for (int i = 0; i < 100; i++)
	{
		OBJ gameclear2_moji = GAMECLEAR2_MOJI[i];
		if (gameclear2_moji.state == MOJI_NASI) break;
		obj_draw(gameclear2_moji);
	}
}

//ゲームオーバー判定
void game_judge()
{
	if (jiki.state == JIKI_HAKAI_STATE & jiki.life <= 0)
	{
		game_state = GAMEOVER_STATE;
		sound_perform(GAMEOVER_SOUND);
	}
	else if (tekiki.state == TEKIKI_HAKAI_STATE & tekiki.life <= 0)
	{
		game_state = GAMECLEAR_STATE;
		sound_perform(GAMECLEAR_SOUND);
	}
}
#pragma endregion
