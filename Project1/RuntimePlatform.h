#pragma once
#include "dx6.h"
#include "GameTypes.h"
#include <dsound.h>
#include <wrl/client.h>
#include <filesystem>
#include <map>
#include <string>

namespace Shooting
{
template<class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

// 実行ファイル基準のI/Oを集約し、起動時の作業ディレクトリに依存させない。
/// <summary>
/// EXEを基準に素材・記録・ログの参照先を解決する。
/// </summary>
class AssetStore
{
public:
    AssetStore();
    std::filesystem::path Image(const wchar_t* name) const;
    std::filesystem::path Audio(const wchar_t* name) const;
    void Log(const std::wstring& message) const;
    const std::filesystem::path& Root() const { return _root; }
private:
    std::filesystem::path Resolve(const wchar_t* folder, const wchar_t* name) const;
    std::filesystem::path _root; // EXEが置かれている基準フォルダ
};

/// <summary>
/// 3ステージの最高得点を保持し、クリア時の更新と安全な保存を担当する。
/// </summary>
class HighScores
{
public:
    explicit HighScores(const AssetStore& assets);
    bool RecordClear(int stage, int score);
    int Get(int stage) const { return _scores[stage]; }
private:
    const AssetStore& _assets; // 先に生成された素材管理への非所有参照
    std::array<int, 3> _scores{}; // ステージ1～3の保存済みハイスコア
};

// DirectSoundのバッファはComPtrが所有する。音声失敗はゲーム起動の失敗にしない。
/// <summary>
/// 音声バッファの寿命とBGM・SEの再生を管理する。
/// </summary>
class AudioSystem
{
public:
    explicit AudioSystem(const AssetStore& assets);
    void Play(Sound sound);
    void StopBgm();
    void SetPaused(bool isPaused);
private:
    ComPtr<IDirectSoundBuffer> Load(const wchar_t* name);
    const AssetStore& _assets; // 先に生成された素材管理への非所有参照
    ComPtr<IDirectSound8> _device; // 音声デバイスを所有し、破棄時に自動解放する
    std::map<Sound, ComPtr<IDirectSoundBuffer>> _buffers; // 用途別に読み込んだ元の音声バッファ
    std::map<Sound, std::vector<ComPtr<IDirectSoundBuffer>>> _voices; // 同じSEを重ねて鳴らす複製バッファのプール
    Sound _bgm = Sound::StageBgm; // 停止・再開の対象となるBGMの種類
    bool _hasBgm = false, _isPaused = false; // 再開できる曲があるかと、最後に反映したPause状態
};

enum class Image
{
    Player, Charge, Charged, Enemy, Bullet, Shot, ChargeShot, Laser,
    Ground, Sky, Explosion, PlayerExplosion,
    SkillBomb, SkillBarrier, SkillSlow, SkillPower
};
/// <summary>
/// D3D描画資源を所有し、ゲームの論理座標を実ウィンドウへ表示する。
/// </summary>
class Canvas
{
public:
    explicit Canvas(const AssetStore& assets);
    ~Canvas();
    bool Begin();
    void End();
    void Rect(float x, float y, float width, float height, D3DCOLOR color);
    void Circle(Vec2 center, float radius, D3DCOLOR color);
    void Text(float x, float y, const std::wstring& text, D3DCOLOR color = 0xffffffff, bool isLarge = false);
    void Sprite(Image image, Vec2 center, float width, float height, D3DCOLOR color = 0xffffffff, int frame = 0);
    void Background(float scroll, int stage);
    RECT Destination() const;
private:
    struct Texture { ComPtr<IDirect3DTexture9> texture; RECT source{}; int columns = 1, frameCount = 1; }; // 所有画像、1コマの範囲、横のコマ数、有効な総コマ数
    void Load(Image image, const wchar_t* name, RECT source, int columns = 1, int frames = 1, int pixelSize = 0);
    const AssetStore& _assets; // 先に生成された素材管理への非所有参照
    std::map<Image, Texture> _textures; // 画像IDから表示元矩形と所有テクスチャを引く表
    ComPtr<IDirect3DTexture9> _white; // 矩形・円の色付けに共用する1ピクセルの白画像
    ComPtr<ID3DXFont> _font, _largeFont; // 通常文字と見出し文字のフォント資源
    bool _isLost = false; // デバイス喪失をSpriteとフォントへ通知済みか
};

/// <summary>
/// 前回入力を保持し、長押しと一度の押下を区別した値を返す。
/// </summary>
class InputSystem
{
public:
    Input Read(const Canvas& canvas);
private:
    bool _oldClick = false, _oldFullscreen = false; // 長押しを押下エッジと区別する前回の入力
};
void ToggleFullscreen();
}
