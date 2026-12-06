#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// DirectXに依存しない論理座標。400×480を全画面でも維持する。
namespace Shooting
{
constexpr float kWidth = 400.0f; // 全画面でも変わらないゲーム内の横幅
constexpr float kHeight = 480.0f; // 全画面でも変わらないゲーム内の高さ
constexpr float kPi = 3.14159265358979323846f; // 角度変換に用いる円周率
/// <summary>
/// 描画APIに依存しない二次元の座標・速度。
/// </summary>
struct Vec2
{
    float x = 0, y = 0;
    Vec2 operator+(Vec2 other) const { return {x + other.x, y + other.y}; }
    Vec2 operator-(Vec2 other) const { return {x - other.x, y - other.y}; }
    Vec2 operator*(float scale) const { return {x * scale, y * scale}; }
};
// 座標差なら距離、速度なら速さを返す。円形判定と移動速度の統一に共用する。
inline float Length(Vec2 value) { return std::sqrt(value.x * value.x + value.y * value.y); }
// 長さ0付近の除算を避け、向きが決められないときは下方向を返す。
inline Vec2 Normalize(Vec2 value) { float length = Length(value); return length > 0.001f ? value * (1 / length) : Vec2{0, 1}; }
// 仕様の角度を唯一ここで画面座標に変換する。90°は上、270°は下。
inline Vec2 Direction(float degrees) { float r = degrees * kPi / 180; return {std::cos(r), -std::sin(r)}; }
// 二つの中心間距離が半径の合計以下なら接触している。
inline bool Hit(Vec2 a, float ar, Vec2 b, float br) { return Length(a - b) <= ar + br; }
// 中心だけでなく余白rまで画面から離れたときに画面外とみなす。
inline bool Outside(Vec2 p, float r) { return p.x < -r || p.x > kWidth + r || p.y < -r || p.y > kHeight + r; }
// 残秒を0未満にしない。無敵・点滅・CTの終了条件を共通化する。
inline void TickDown(float& value, float dt) { value = std::max(0.0f, value - dt); }

// 操作画面と専用の死亡/撃破演出を別状態にし、どの更新を許可するか選ぶ。
enum class Scene { Title, StageSelect, SkillSelect, Playing, Pause, PlayerDeath, BossDeath, GameOver, Clear };
// Noneだけが未装備を示す負の値。配列の添字へ変換する前に未装備を除外する。
enum class Skill { None = -1, Bomb, Invincible, Slow, Power };
enum class Sound { Shot, Charge, Hurt, Explosion, Skill, Start, GameOver, Clear, StageBgm, BossBgm };
enum class BulletMotion { Straight, Homing, Following, StopHoming, Accelerating, Split, Expanding };
// Noneが有効弾。発射元の撃破で消えたのか、自然退出したのかも区別して保持する。
enum class RemovalReason { None, OutOfBounds, OwnerDefeated, Hit, Split, SceneChange };
enum class Movement { Straight, Zigzag, Shuttle };
/// <summary>
/// 1更新で取得したキーとマウスの操作情報。
/// </summary>
struct Input
{
    Vec2 movement; // キーボードから作った移動方向。斜めの正規化はPlayerが行う
    bool isShotHeld = false, isShotPressed = false; // 長押し中か、今回新しく押されたか
    bool isInvincibilityHeld = false; // 確認用の常時無敵切替に使うMキーの長押し状態
    std::array<bool, 2> isSkillPressed{}; // SpaceとShiftの今回の押下
    bool isClick = false, isFullscreenPressed = false, hasFocus = true; // クリック、全画面切替の押下、自ウィンドウのフォーカス
    Vec2 mouse{-1, -1}; // 論理座標へ変換したマウス位置。黒帯は無効座標
};
/// <summary>
/// 自機の位置・HP・射撃時計・表示姿勢を保持する。
/// </summary>
struct Player
{
    Vec2 position{kWidth / 2, kHeight - 55}; // 自機の初期位置。画面下側の中央
    int health = 5; // 現在HP。開始時とリトライ時は最大の5
    int spriteFrame = 2; // 自機シートの中央姿勢。左右の傾きは移動時だけ更新する。
    float invincible = 0, charge = 0, shotWait = 0, laserWait = 0, muzzle = 0; // 被弾無敵、充電、次弾待ち、レーザー待ち、発射光の各時計
    bool hasChargeSound = false; // 同じチャージ完了音を毎フレーム鳴らさないための通知済み状態
    void Move(Vec2 movement, float dt);
    bool TryDamage(bool isProtected);
};
/// <summary>
/// 自機弾の位置と基礎ダメージ。一度命中したら無効になる。
/// </summary>
struct PlayerBullet
{
    Vec2 position, velocity; // 中心位置と毎秒の移動速度
    float radius = 3; // プレイヤー弾の当たり判定半径
    int baseDamage = 1; // 倍率を掛ける前の威力。通常1、チャージ2
    bool isAlive = true; // まだ命中や画面外退出で無効になっていないか
};
/// <summary>
/// 発射元と移動方式を持つ敵弾。削除理由も保持する。
/// </summary>
struct EnemyBullet
{
    Vec2 position, velocity; // 中心位置と毎秒の移動速度
    std::uint32_t owner = 0; // 発射元の敵を示すID。敵の撃破時に同じIDの弾だけを消す
    BulletMotion motion = BulletMotion::Straight; // 直進・誘導・分裂など、この弾の移動方式
    float radius = 5, age = 0, steeringDuration = 2, turnSpeed = 1.8f; // 判定半径、生成からの秒数、誘導継続秒、最大旋回速度
    RemovalReason removal = RemovalReason::None; // 無効になった原因。自然退出と発射元の撃破を区別する
    bool IsAlive() const { return removal == RemovalReason::None; }
};
/// <summary>
/// 通常敵一体の進行状態。種類別の固定設定はGameDataに置く。
/// </summary>
struct Enemy
{
    std::uint32_t id = 0; // 通常敵を識別するID。コンテナ添字が変わっても同じ敵を識別できる
    int type = 0, health = 1; // 敵定義の添字と現在HP
    Vec2 position, velocity; // 中心位置と毎秒の移動速度
    float age = 0, shotWait = 1, flash = 0; // 生存経過秒、次弾までの秒数、非致死ダメージの点滅残秒
    int burstRemaining = 0; // N06で現在の連射内に発射した回数
    bool isAlive = true, hasEntered = false; // 生存中かと、一度でも画面内へ入ったか
};
/// <summary>
/// ボスのHP、往復移動、攻撃順とフェーズ移行の予約。
/// </summary>
struct Boss
{
    bool isPresent = false, isAlive = false, isPhasePending = false; // 出現済みか、生存中か、攻撃完了後のフェーズ切替が予約中か
    Vec2 position{kWidth / 2, 90}; // ボスが往復する画面上部の位置
    int health = 0, maxHealth = 0, phase = 1, sequence = 0, attack = 0, volley = 0; // 現在HP、最大HP、内部フェーズ、攻撃順添字、攻撃ID、斉射回数
    float direction = 1, attackTime = 0, shotWait = 0, wait = 0, flash = 0; // 往復方向、攻撃経過秒、発射待ち、攻撃間待機、被弾点滅
    static constexpr std::uint32_t kOwner = 0xffffffffu; // 通常敵と衝突しないボス弾専用の発射元ID
};
/// <summary>
/// 戦闘ロジックと独立して表示する一時的な演出。
/// </summary>
struct Effect
{
    Vec2 position;
    float age = 0, duration = 0.45f, size = 40; // 表示経過秒、表示寿命、表示サイズ
    bool isBomb = false; // 爆発シートではなくボムの拡張円を描くか
};
/// <summary>
/// 予告とダメージ有効時間を持つ縦ビーム。
/// </summary>
struct Beam
{
    float x = 0, age = 0; // ビームの横位置と予告開始からの経過秒
    static constexpr float kWarning = 1.0f, kDuration = 1.6f, kHalfWidth = 15; // 予告秒、予告を含む寿命、横方向の半幅
    bool IsActive() const { return age >= kWarning && age < kDuration; }
};
struct GameEvent { Sound sound; }; // 戦闘側から音声側へ渡す再生要求
}
