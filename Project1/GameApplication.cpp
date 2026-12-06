#include "GameApplication.h"
#include <iomanip>
#include <sstream>

namespace Shooting
{
namespace
{
constexpr D3DCOLOR kInk = 0xffe4eefb, kMuted = 0xffa3b6cf, kAccent = 0xff62dbeb;
constexpr std::array<Image, 4> kSkillIcons{Image::SkillBomb, Image::SkillBarrier, Image::SkillSlow, Image::SkillPower};
///////////////////////////////////////////////////////
/// <summary>
/// 秒数を分:秒へ整形し、HUDと結果画面で表示形式を揃える。
/// </summary>
std::wstring Clock(float time)
{
    int seconds = static_cast<int>(time);
    std::wostringstream stream; stream << seconds / 60 << L":" << std::setfill(L'0') << std::setw(2) << seconds % 60;
    return stream.str();
}
///////////////////////////////////////////////////////
/// <summary>
/// 未装備の枠はハイフン、装備済みなら表示名へ変換する。
/// </summary>
std::wstring SkillName(Skill skill) { return skill == Skill::None ? L"-" : kSkillNames[static_cast<int>(skill)]; }
}
///////////////////////////////////////////////////////
/// <summary>
/// 参照先となる素材管理を先に作り、その後で保存・音声・描画を準備する。
/// </summary>
GameApplication::GameApplication() : _highScores(_assets), _audio(_assets), _canvas(_assets) {}
///////////////////////////////////////////////////////
/// <summary>
/// 表示状態を切り替え、演出用時計を最初から数え直す。
/// Pauseへ入るときと出るときの音声停止・再開も同期する。
/// </summary>
void GameApplication::ChangeScene(Scene scene)
{
    _scene = scene; _sceneTime = 0;
    _audio.SetPaused(scene == Scene::Pause);
}
///////////////////////////////////////////////////////
/// <summary>
/// 選択したステージを初期状態から開始し、開始時BGMイベントを再生する。
/// </summary>
void GameApplication::StartStage()
{
    _world.Start(_selectedStage); _isSaveFailed = false;
    ChangeScene(Scene::Playing); DispatchEvents();
}
///////////////////////////////////////////////////////
/// <summary>
/// 押下した瞬間のマウス論理座標が指定矩形内かを返す。
/// 長押しによるボタン処理の連続実行は入力層で抑止済み。
/// </summary>
bool GameApplication::IsClicked(float x, float y, float width, float height) const
{
    auto mouse = _frameInput.mouse;
    return _frameInput.isClick && mouse.x >= x && mouse.x < x + width && mouse.y >= y && mouse.y < y + height;
}
///////////////////////////////////////////////////////
/// <summary>
/// 戦闘が発行したイベントを音声層へ渡す。
/// WorldにWAV名やDirectSoundの具体的な操作を持たせない。
/// </summary>
void GameApplication::DispatchEvents()
{
    for (const auto& event : _world.TakeEvents()) _audio.Play(event.sound);
}
///////////////////////////////////////////////////////
/// <summary>
/// 入力取得後、現在のシーンに許可された処理だけを更新する。
/// 死亡演出とボス撃破演出を通常プレイから分け、止める時計を明確にする。
/// </summary>
void GameApplication::Update(float dt)
{
    _frameInput = _input.Read(_canvas);
    // プレイ中だけ長押しを受け付ける。Pause・他画面・フォーカス喪失では
    // 押下途中の秒数を破棄するが、切替済みのON/OFF自体は保持する。
    _world.UpdateInvincibilityToggle(_scene == Scene::Playing && _frameInput.hasFocus &&
        _frameInput.isInvincibilityHeld, dt);
    // 全シーン共通の操作なので、現在シーンによる分岐より先に受け付ける。
    if (_frameInput.isFullscreenPressed) ToggleFullscreen();
    _menuTime += dt; _sceneTime += dt;
    if (_scene == Scene::Playing)
    {
        // フォーカスを失った場合もPauseへ移し、不在中の被弾を防ぐ。
        if (!_frameInput.hasFocus || IsClicked(326, 8, 66, 26)) { ChangeScene(Scene::Pause); return; }
        _world.Update(_frameInput, dt); DispatchEvents();
        if (_world.IsCleared())
        {
            _audio.StopBgm();
            _isSaveFailed = !_highScores.RecordClear(_selectedStage, _world.Score());
            ChangeScene(Scene::BossDeath);
        }
        else if (_world.GetPlayer().health <= 0)
        { _audio.StopBgm(); ChangeScene(Scene::PlayerDeath); }
        return;
    }
    // 通常のWorld更新へ入れず、死亡演出用のシーン時計だけで遷移を決める。
    if (_scene == Scene::PlayerDeath)
    {
        // Worldを一切更新せず、プレイヤー消滅描画に使うsceneTimeだけを進める。
        if (_sceneTime >= 1) { ChangeScene(Scene::GameOver); _audio.Play(Sound::GameOver); }
        return;
    }
    // クリア演出では移動専用更新だけを呼び、確定済みの得点と時間を守る。
    if (_scene == Scene::BossDeath)
    {
        _world.UpdateClearMovement(_frameInput, dt);
        if (_sceneTime >= 2) { ChangeScene(Scene::Clear); _audio.Play(Sound::Clear); }
        return;
    }
    HandleMenu();
}
///////////////////////////////////////////////////////
/// <summary>
/// メニュー上のクリックをシーン遷移や装備変更へ変換する。
/// プレイヤーの移動や照準にはマウスを使用しない。
/// </summary>
void GameApplication::HandleMenu()
{
    switch (_scene)
    {
    case Scene::Title:
        if (IsClicked(70, 252, 260, 48)) { _audio.Play(Sound::Start); ChangeScene(Scene::StageSelect); }
        if (IsClicked(130, 317, 140, 34)) PostMessageW(h_WIN, WM_CLOSE, 0, 0);
        break;
    case Scene::StageSelect:
        for (int stage = 0; stage < 3; ++stage)
            if (IsClicked(24, 124.0f + stage * 80, 352, 68)) { _selectedStage = stage; ChangeScene(Scene::SkillSelect); return; }
        if (IsClicked(24, 408, 110, 34)) ChangeScene(Scene::Title);
        break;
    case Scene::SkillSelect:
        if (IsClicked(24, 68, 172, 43)) _selectedSlot = 0;
        if (IsClicked(204, 68, 172, 43)) _selectedSlot = 1;
        for (int skill = 0; skill < 4; ++skill)
            if (IsClicked(24, 139.0f + skill * 51, 352, 45)) _world.Skills().Equip(_selectedSlot, static_cast<Skill>(skill));
        if (IsClicked(24, 351, 130, 30)) _world.Skills().Equip(_selectedSlot, Skill::None);
        if (IsClicked(188, 351, 188, 30)) _selectedSlot = 1 - _selectedSlot;
        if (IsClicked(80, 398, 240, 38)) StartStage();
        else if (IsClicked(24, 445, 100, 26)) ChangeScene(Scene::StageSelect);
        break;
    case Scene::Pause:
        if (IsClicked(80, 208, 240, 42)) ChangeScene(Scene::Playing);
        else if (IsClicked(80, 267, 240, 42)) StartStage();
        else if (IsClicked(80, 326, 240, 42)) { _audio.StopBgm(); _world.LeaveStage(); ChangeScene(Scene::StageSelect); }
        break;
    case Scene::GameOver:
    case Scene::Clear:
        if (IsClicked(80, 327, 240, 40)) StartStage();
        else if (IsClicked(80, 384, 240, 40)) { _world.LeaveStage(); ChangeScene(Scene::StageSelect); }
        break;
    default: break;
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// 選択中とマウス位置に応じたボタンの見た目を描く。
/// クリックによる操作確定はHandleMenu側で行う。
/// </summary>
void GameApplication::Button(float x, float y, float width, float height, const std::wstring& label, bool isSelected)
{
    auto mouse = _frameInput.mouse;
    bool isHovered = mouse.x >= x && mouse.x < x + width && mouse.y >= y && mouse.y < y + height;
    _canvas.Rect(x, y, width, height, isSelected ? 0xff277183 : (isHovered ? 0xff304b6a : 0xe51a2b45));
    _canvas.Rect(x, y, 3, height, isSelected || isHovered ? kAccent : 0xff527292);
    if (!label.empty()) _canvas.Text(x + 12, y + (height - 20) / 2, label, kInk);
}
///////////////////////////////////////////////////////
/// <summary>
/// 背景、戦闘、HUD、前面メニューの順で現在シーンを描く。
/// 描画ができないデバイス状態ではそのフレームの描画を省略する。
/// </summary>
void GameApplication::Draw()
{
    // デバイス喪失中は描画要求を送らず、次のフレームで復帰を待つ。
    if (!_canvas.Begin()) return;
    bool isWorld = _scene == Scene::Playing || _scene == Scene::Pause || _scene == Scene::PlayerDeath || _scene == Scene::BossDeath;
    _canvas.Background(isWorld ? _world.Scroll() : _menuTime * 15, _selectedStage);
    if (isWorld) { DrawWorld(); DrawHud(); }
    if (_scene == Scene::Pause)
    {
        _canvas.Rect(0, 0, 400, 480, 0xd9081023);
        _canvas.Text(142, 117, L"PAUSE", kInk, true);
        _canvas.Text(91, 166, L"ゲーム内の時間は停止中です", kMuted);
        Button(80, 208, 240, 42, L"ゲームに戻る");
        Button(80, 267, 240, 42, L"リトライ");
        Button(80, 326, 240, 42, L"ステージセレクトへ");
    }
    else if (_scene == Scene::GameOver || _scene == Scene::Clear) DrawResult(_scene == Scene::Clear);
    else if (!isWorld) DrawMenu();
    _canvas.End();
}
///////////////////////////////////////////////////////
/// <summary>
/// 戦闘データを読み、機体・弾・予告・爆発を描画する。
/// ここでHPや経過時間を変更せず、描画回数が戦闘の結果へ影響しないようにする。
/// </summary>
void GameApplication::DrawWorld()
{
    const auto& player = _world.GetPlayer();
    const auto& boss = _world.GetBoss();
    constexpr std::array<D3DCOLOR, 9> enemyColors{
        0xffb8d9ff, 0xffffcf8b, 0xffafe7c4, 0xff94c9ff, 0xff8ce2e6,
        0xfff5b88e, 0xffff8fa9, 0xffc4a7ff, 0xffff7183
    };
    for (const auto& enemy : _world.Enemies())
    {
        if (!enemy.isAlive) continue;
        float size = kEnemies[enemy.type].radius * 2.1f;
        _canvas.Sprite(Image::Enemy, enemy.position, size, size * 1.15f, enemy.flash > 0 ? 0xffffffff : enemyColors[enemy.type]);
        // 同素材の機体でも固有種を判別できる識別灯。
        _canvas.Circle(enemy.position + Vec2{0, 4}, 2.5f, enemyColors[enemy.type]);
    }
    if (boss.isAlive)
    {
        constexpr std::array<D3DCOLOR, 3> colors{0xffaacfff, 0xffffbd8f, 0xffff8fa8};
        _canvas.Sprite(Image::Enemy, boss.position, 76, 96, boss.flash > 0 ? 0xffffffff : colors[_selectedStage]);
    }
    if (_world.Level() == 5 && _scene != Scene::BossDeath && _scene != Scene::PlayerDeath)
    {
        for (float offset : {-18.0f, 18.0f})
            _canvas.Sprite(Image::Laser, {player.position.x + offset, player.position.y / 2}, 6, player.position.y, 0xcc77f6ff);
    }
    for (const auto& shot : _world.Shots())
        if (shot.isAlive) _canvas.Sprite(shot.baseDamage == 2 ? Image::ChargeShot : Image::Shot, shot.position,
            shot.baseDamage == 2 ? 17.0f : 9.0f, shot.baseDamage == 2 ? 26.0f : 14.0f,
            _world.Skills().IsActive(Skill::Power) ? 0xffffb8f5 : 0xffffffff);
    for (const auto& bullet : _world.Bullets())
    {
        if (!bullet.IsAlive()) continue;
        D3DCOLOR color = _world.Skills().IsActive(Skill::Slow) ? 0xff8feaff : 0xffffbfc5;
        if (bullet.motion == BulletMotion::Split) color = 0xffffde67;
        if (bullet.motion == BulletMotion::StopHoming) color = 0xffd8a1ff;
        _canvas.Sprite(Image::Bullet, bullet.position, bullet.radius * 2.5f, bullet.radius * 2.5f, color);
    }
    for (const auto& beam : _world.Beams())
    {
        if (beam.IsActive())
        {
            _canvas.Rect(beam.x - Beam::kHalfWidth, 0, Beam::kHalfWidth * 2, 480, 0xaaff6a82);
            _canvas.Rect(beam.x - 4, 0, 8, 480, 0xfffff1ec);
        }
        else
        {
            _canvas.Rect(beam.x - Beam::kHalfWidth, 0, Beam::kHalfWidth * 2, 480, 0x44ff9e51);
            for (int y = 0; y < 480; y += 28) _canvas.Rect(beam.x - 1, static_cast<float>(y), 2, 15, 0xffffc470);
            _canvas.Text(beam.x - 25, 170, L"予告", 0xffffd080);
        }
    }
    if (_scene != Scene::PlayerDeath)
    {
        bool isBlinkVisible = player.invincible <= 0 || static_cast<int>(player.invincible * 14) % 2 == 0;
        // 被弾無敵中も自機の状態は維持し、表示するフレームだけを間引いて点滅させる。
        if (isBlinkVisible)
        {
            Image image = player.charge >= 2 ? Image::Charged : (player.charge > 0.7f ? Image::Charge : Image::Player);
            if (player.charge >= 2) _canvas.Circle(player.position, 22 + 2 * std::sin(_menuTime * 9), 0x6666efff);
            _canvas.Sprite(image, player.position, 32, 32, 0xffffffff, player.spriteFrame);
        }
        if (player.muzzle > 0 && _scene == Scene::Playing) _canvas.Circle(player.position + Vec2{0, -19}, 6, 0xccafffff);
        for (const auto& slot : _world.Skills().Slots())
        {
            if (slot.skill == Skill::Invincible && slot.active > 0 && (slot.active > 1 || static_cast<int>(slot.active * 12) % 2 == 0))
            {
                _canvas.Circle(player.position, 25, 0x554ae8fc); _canvas.Circle(player.position, 19, 0x446cdfff);
            }
            if (slot.skill == Skill::Power && slot.active > 0) _canvas.Circle(player.position + Vec2{0, 17}, 9, 0x99f88cff);
        }
    }
    for (const auto& effect : _world.Effects())
    {
        if (effect.isBomb) _canvas.Circle(effect.position, effect.size * effect.age / effect.duration, 0x6689f7ff);
        else _canvas.Sprite(Image::Explosion, effect.position, effect.size, effect.size, 0xffffffff, static_cast<int>(effect.age / effect.duration * 16));
    }
    // 通常のWorld更新へ入れず、死亡演出用のシーン時計だけで遷移を決める。
    if (_scene == Scene::PlayerDeath)
        _canvas.Sprite(Image::PlayerExplosion, player.position, 85, 85, 0xffffffff, static_cast<int>(_sceneTime * 25));
    // クリア演出では移動専用更新だけを呼び、確定済みの得点と時間を守る。
    if (_scene == Scene::BossDeath)
    {
        // 同じ爆発シートを段階的に重ね、2秒間のボス消滅演出にする。
        for (int i = 0; i < 5; ++i)
        {
            float age = _sceneTime - i * 0.28f;
            if (age >= 0 && age < 0.8f)
                _canvas.Sprite(Image::Explosion, boss.position + Vec2{std::sin(i * 5.0f) * 32, std::cos(i * 3.0f) * 24},
                    120, 120, 0xffffffff, static_cast<int>(age / 0.8f * 16));
        }
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// HP、スコア、ボスHPとスキル枠を論理画面上へ重ねて描く。
/// </summary>
void GameApplication::DrawHud()
{
    if (_world.IsInvincibilityEnabled())
    {
        _canvas.Rect(6, 94, 228, 22, 0xd9091225);
        _canvas.Text(10, 95, L"無敵 ON  / M長押しで解除", 0xffffdd7a);
    }
    const auto& player = _world.GetPlayer();
    const auto& boss = _world.GetBoss();
    _canvas.Rect(0, 0, 400, 55, 0xc5091225);
    _canvas.Text(9, 4, L"STAGE " + std::to_wstring(_selectedStage + 1) + L"   " + Clock(_world.Time()), kInk);
    std::wstring hearts;
    for (int i = 0; i < 5; ++i) hearts += i < player.health ? L"♥" : L"♡";
    _canvas.Text(9, 28, hearts, 0xffff98ad);
    _canvas.Text(124, 28, L"SCORE " + std::to_wstring(_world.Score()) + L"   Lv." + std::to_wstring(_world.Level()), kInk);
    Button(326, 8, 66, 26, L"II");
    if (boss.isAlive)
    {
        _canvas.Rect(80, 59, 240, 7, 0xff282a42);
        _canvas.Rect(80, 59, 240.0f * boss.health / boss.maxHealth, 7, 0xfffa849c);
        _canvas.Text(90, 68, L"BOSS  P" + std::to_wstring(boss.phase) + L"  #" + std::to_wstring(boss.attack), 0xffffced8);
    }
    DrawSkillHud();
    if ((_world.Level() == 2 || _world.Level() == 3) && player.charge > 0)
    {
        _canvas.Rect(12, 457, 100, 5, 0xff21394e);
        _canvas.Rect(12, 457, player.charge / 2 * 100, 5, kAccent);
        _canvas.Text(12, 433, player.charge >= 2 ? L"CHARGE READY" : L"CHARGING", kAccent);
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// 2枠の装備と再使用状態を小さなアイコンで表示する。
/// 発動中とCTを色・残秒で区別し、未装備の枠はハイフンにする。
/// </summary>
void GameApplication::DrawSkillHud()
{
    // 右下の2枠を横並びに集約。戦闘中は長いスキル名/説明を出さず、
    // イラスト、操作キー、残り秒数だけで種類と再使用までの状態を伝える。
    for (int index = 0; index < 2; ++index)
    {
        const auto& slot = _world.Skills().Slots()[index];
        float x = 278.0f + index * 58;
        constexpr float kY = 398, kTileWidth = 52, kTileHeight = 76;
        bool isEquipped = slot.skill != Skill::None;
        bool isActive = slot.active > 0;
        // 実際の発動判定と同じ条件を使い、使用可能表示と入力結果を一致させる。
        bool isReady = slot.CanActivate();
        D3DCOLOR accent = isActive ? 0xff90f7ab : (isReady ? kAccent : 0xff63748c);
        _canvas.Rect(x, kY, kTileWidth, kTileHeight, accent);
        _canvas.Rect(x + 1, kY + 1, kTileWidth - 2, kTileHeight - 2, 0xec0a1427);
        _canvas.Text(x + 5, kY + 1, index == 0 ? L"Space" : L"Shift", kMuted);
        if (isEquipped)
        {
            _canvas.Sprite(kSkillIcons[static_cast<int>(slot.skill)], {x + 26, kY + 37}, 32, 32,
                slot.cooldown > 0 ? 0xff78869a : 0xffffffff);
            std::wstring status = L"OK";
            if (isActive) status = L"ON " + std::to_wstring(slot.RemainingSeconds()) + L"s";
            else if (slot.cooldown > 0) status = L"CT " + std::to_wstring(slot.RemainingSeconds()) + L"s";
            _canvas.Text(x + (isReady ? 16 : 4), kY + 54, status, accent);
            float fraction = 1;
            int skill = static_cast<int>(slot.skill);
            if (isActive) fraction = slot.active / kSkillDurations[skill];
            else if (slot.cooldown > 0) fraction = 1 - slot.cooldown / kSkillCooldowns[skill];
            _canvas.Rect(x + 2, kY + 72, (kTileWidth - 4) * std::clamp(fraction, 0.0f, 1.0f), 2, accent);
        }
        else
        {
            _canvas.Text(x + 22, kY + 27, L"-", kMuted);
        }
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// タイトル・ステージ選択・装備選択の画面を描画する。
/// </summary>
void GameApplication::DrawMenu()
{
    _canvas.Rect(0, 0, 400, 480, 0xa0071022);
    if (_scene == Scene::Title)
    {
        _canvas.Text(44, 92, L"VERTICAL STRIKE", kInk, true);
        _canvas.Text(85, 141, L"3 STAGES / 4 SKILLS", kAccent);
        _canvas.Sprite(Image::Player, {200, 205}, 48, 48, 0xffffffff, 2);
        Button(70, 252, 260, 48, L"ステージを選ぶ"); Button(130, 317, 140, 34, L"終了");
        _canvas.Text(30, 381, L"移動: WASD / 矢印    攻撃: X", kMuted);
        _canvas.Text(30, 405, L"スキル: Space / Shift    UI: マウス", kMuted);
        _canvas.Text(30, 429, L"全画面: Ctrl + ＋   (テンキーも対応)", kMuted);
    }
    else if (_scene == Scene::StageSelect)
    {
        _canvas.Text(27, 38, L"STAGE SELECT", kInk, true);
        _canvas.Text(27, 83, L"ハイスコアはクリア時のみ保存", kMuted);
        for (int stage = 0; stage < 3; ++stage)
        {
            float y = 124.0f + stage * 80;
            Button(24, y, 352, 68, L"");
            _canvas.Text(36, y + 5, L"STAGE " + std::to_wstring(stage + 1) + L"   BEST " + std::to_wstring(_highScores.Get(stage)), kInk);
            _canvas.Text(36, y + 33, kStages[stage].description, kMuted);
        }
        Button(24, 408, 110, 34, L"タイトルへ");
    }
    else if (_scene == Scene::SkillSelect)
    {
        _canvas.Text(24, 18, L"SKILL SELECT", kInk, true);
        for (int slot = 0; slot < 2; ++slot)
        {
            float x = slot == 0 ? 24.0f : 204.0f;
            Skill skill = _world.Skills().Slots()[slot].skill;
            Button(x, 68, 172, 43, L"", _selectedSlot == slot);
            // 未装備を画像配列の添字に変換せず、ハイフンだけで表す。
            if (skill != Skill::None) _canvas.Sprite(kSkillIcons[static_cast<int>(skill)], {x + 20, 89}, 24, 24);
            _canvas.Text(x + 38, 78, std::to_wstring(slot + 1) + L": " + SkillName(skill), kInk);
        }
        _canvas.Text(24, 114, L"最大2種 / CT後に何度でも使用可能", kMuted);
        const std::array<const wchar_t*, 4> descriptions{L"全敵に2ダメージ / CT 5秒", L"4秒間ダメージ無効 / CT 8秒", L"5秒間 弾速×0.7 / CT 5秒", L"4秒間 武器威力×2 / CT 5秒"};
        for (int skill = 0; skill < 4; ++skill)
        {
            float y = 139.0f + skill * 51;
            Button(24, y, 352, 45, L"", _world.Skills().Slots()[_selectedSlot].skill == static_cast<Skill>(skill));
            _canvas.Sprite(kSkillIcons[skill], {50, y + 22}, 32, 32);
            _canvas.Text(76, y + 1, kSkillNames[skill], kInk);
            _canvas.Text(76, y + 22, descriptions[skill], kMuted);
        }
        Button(24, 351, 130, 30, L"この枠を外す"); Button(188, 351, 188, 30, L"もう一方の枠を選ぶ");
        Button(80, 398, 240, 38, L"STAGE " + std::to_wstring(_selectedStage + 1) + L" を開始");
        Button(24, 445, 100, 26, L"戻る");
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// 確定済みの結果と再挑戦ボタンを表示する。
/// この描画から得点更新やハイスコア保存を繰り返さない。
/// </summary>
void GameApplication::DrawResult(bool isClear)
{
    _canvas.Rect(0, 0, 400, 480, 0xde071022);
    _canvas.Text(isClear ? 90.0f : 105.0f, 74, isClear ? L"STAGE CLEAR" : L"GAME OVER", isClear ? kAccent : 0xffff9eaf, true);
    _canvas.Text(80, 143, L"STAGE " + std::to_wstring(_selectedStage + 1), kMuted);
    _canvas.Text(80, 182, L"最終スコア   " + std::to_wstring(_world.Score()), kInk);
    _canvas.Text(80, 217, std::wstring(isClear ? L"クリア時間   " : L"生存時間     ") + Clock(_world.Time()), kInk);
    if (isClear) _canvas.Text(80, 252, L"残りHP       " + std::to_wstring(_world.GetPlayer().health), kInk);
    else _canvas.Text(80, 252, L"ハイスコアは更新されません", kMuted);
    if (_isSaveFailed) _canvas.Text(45, 287, L"保存失敗: diagnostics.log を確認", 0xffffbf82);
    Button(80, 327, 240, 40, L"リトライ"); Button(80, 384, 240, 40, L"ステージセレクトへ戻る");
}
}
