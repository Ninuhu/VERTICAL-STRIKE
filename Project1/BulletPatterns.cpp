#include "BulletPatterns.h"

namespace Shooting
{
namespace
{
constexpr std::size_t kBulletLimit = 6000;
using Pattern = void (*)(PatternContext&);
struct PatternEntry { int id; Pattern emit; };
// 新パターンはここに登録する。Worldの進行処理やフェーズ処理には触れない。
const std::array<PatternEntry, 11> kBossPatterns{{
    {0, [](PatternContext& c) { c.Fan(270, 3, 14, 110); }},
    {1, [](PatternContext& c) { c.Aim(135); }},
    // #17: 発射時は遅く、移動更新で徐々に速くなる5方向弾。
    {17, [](PatternContext& c) { c.Fan(270, 5, 15, 55, BulletMotion::Accelerating); }},
    // #10: ここでは親弾だけを作り、時限分裂は弾の更新側で一度だけ実行する。
    {10, [](PatternContext& c) { c.Aim(70, BulletMotion::Split, 9); }},
    // #30: 下側へ向かう角度範囲と速度範囲から乱数を引く。
    {30, [](PatternContext& c) {
        std::uniform_real_distribution<float> direction(205, 335), speed(75, 155);
        for (int i = 0; i < 3; ++i) c.Fire(Direction(direction(c.random)) * speed(c.random));
    }},
    // #23: 経過秒に比例して発射角を減らし、画面上で時計回りの渦を作る。
    {23, [](PatternContext& c) { c.Fan(360 - c.time * 135, 4, 90, 105); }},
    // #21: 円状の10発に、移動中も向きを変えながら拡散する方式を与える。
    {21, [](PatternContext& c) { c.Fan(360 - c.time * 65, 10, 36, 65, BulletMotion::Expanding); }},
    // #22: 自機狙い1発と回転する5発を同じ発射タイミングで重ねる。
    {22, [](PatternContext& c) { c.Aim(130); c.Fan(360 - c.time * 115, 5, 72, 95); }},
    // #24: 停止と追従を繰り返す弾。停止周期は移動更新側で管理する。
    {24, [](PatternContext& c) { c.Fan(250, 3, 20, 75, BulletMotion::StopHoming); }},
    {26, [](PatternContext& c) {
        // 3等分領域の中央に同時予告。初回のみ生成し、警告1秒後に有効になる。
        if (c.volley == 0) for (int lane = 0; lane < 3; ++lane) c.beams.push_back({kWidth * (lane + 0.5f) / 3, 0});
    }},
    {31, [](PatternContext& c) { c.Aim(140); c.Fan(270 - c.time * 90, 7, 360.0f / 7, 85, BulletMotion::Accelerating); }}
}};
}
///////////////////////////////////////////////////////
/// <summary>
/// 発射元と基本速度を持つ敵弾を生成する。所有コンテナは呼び出し元のWorldにある。
/// </summary>
void PatternContext::Fire(Vec2 velocity, BulletMotion motion, float radius)
{
    // 画面内密度の上限を設け、長いボス戦でも無制限にメモリを増やさない。
    if (bullets.size() >= kBulletLimit) return;
    EnemyBullet bullet;
    bullet.position = origin; bullet.velocity = velocity; bullet.owner = owner;
    bullet.motion = motion; bullet.radius = radius;
    bullet.steeringDuration = motion == BulletMotion::Following ? 6.0f : 1.8f;
    bullets.push_back(bullet);
}
///////////////////////////////////////////////////////
/// <summary>
/// 中心角を挟んで等間隔に弾を並べ、指定数の扇状弾を生成する。
/// </summary>
void PatternContext::Fan(float angle, int count, float spread, float speed, BulletMotion motion)
{
    for (int i = 0; i < count; ++i) Fire(Direction(angle + (i - (count - 1) * 0.5f) * spread) * speed, motion);
}
///////////////////////////////////////////////////////
/// <summary>
/// 発射時の自機方向を正規化して弾速を与える。以後の追従有無はmotionで決める。
/// </summary>
void PatternContext::Aim(float speed, BulletMotion motion, float radius) { Fire(Normalize(target - origin) * speed, motion, radius); }
///////////////////////////////////////////////////////
/// <summary>
/// 攻撃IDに登録されたStrategyを呼ぶ。未登録IDでは弾を生成しない。
/// </summary>
void BulletPatterns::EmitBoss(int attackId, PatternContext& context)
{
    for (const auto& pattern : kBossPatterns) if (pattern.id == attackId) { pattern.emit(context); return; }
}
///////////////////////////////////////////////////////
/// <summary>
/// N01～N06の敵攻撃を選ぶ。短間隔の連射回数は敵本体側で管理する。
/// </summary>
void BulletPatterns::EmitEnemy(int attackId, float speed, PatternContext& context)
{
    // N01～N06も小さなStrategy表とし、敵定義から選択する。
    using EnemyPattern = void (*)(PatternContext&, float);
    static const std::array<EnemyPattern, 6> patterns{
        [](PatternContext& c, float s) { c.Fire({0, s}); },
        [](PatternContext& c, float s) { c.Fire(Direction(c.origin.x < kWidth / 2 ? 290.0f : 250.0f) * s); },
        [](PatternContext& c, float s) { c.Aim(s, BulletMotion::Homing); },
        [](PatternContext& c, float s) { c.Aim(s, BulletMotion::Following); },
        [](PatternContext& c, float s) { c.Aim(s, BulletMotion::Straight, 10); },
        [](PatternContext& c, float s) { c.Aim(s); }
    };
    if (attackId >= 1 && attackId <= 6) patterns[attackId - 1](context, speed);
}
///////////////////////////////////////////////////////
/// <summary>
/// 敵弾ごとの誘導・停止・加速・分裂を更新する。
/// 減速倍率は移動量だけに掛け、効果終了時に基礎速度を復元する手間をなくす。
/// </summary>
void BulletPatterns::Update(std::vector<EnemyBullet>& bullets, Vec2 target, float dt, bool isSlowed)
{
    std::vector<EnemyBullet> children;
    const float speedScale = isSlowed ? 0.7f : 1.0f;
    for (auto& bullet : bullets)
    {
        // 所有者撃破などで無効にした弾は、そのフレームに分裂や移動をさせない。
        if (!bullet.IsAlive()) continue;
        bullet.age += dt;
        bool isHoming = (bullet.motion == BulletMotion::Homing || bullet.motion == BulletMotion::Following) && bullet.age < bullet.steeringDuration;
        bool isStopped = false;
        if (bullet.motion == BulletMotion::StopHoming)
        {
            isHoming = true;
            isStopped = std::fmod(bullet.age, 1.6f) > 0.9f;
            // 永久追従で滞留しないよう8秒後は直進して画面外へ抜ける。
            if (bullet.age > 8) { isHoming = false; isStopped = false; }
        }
        // 停止中は向きも固定し、追従を再開する区間で旋回を再計算する。
        if (isHoming && !isStopped)
        {
            float speed = Length(bullet.velocity);
            float angle = std::atan2(bullet.velocity.y, bullet.velocity.x);
            Vec2 offset = target - bullet.position;
            float wanted = std::atan2(offset.y, offset.x);
            float change = std::remainder(wanted - angle, 2 * kPi);
            angle += std::clamp(change, -bullet.turnSpeed * dt, bullet.turnSpeed * dt);
            bullet.velocity = {std::cos(angle) * speed, std::sin(angle) * speed};
        }
        // 基本速度自体を増やし、減速スキルの移動倍率とは独立させる。
        if (bullet.motion == BulletMotion::Accelerating)
        {
            float speed = std::min(260.0f, Length(bullet.velocity) + 48 * dt);
            bullet.velocity = Normalize(bullet.velocity) * speed;
        }
        if (bullet.motion == BulletMotion::Expanding)
        {
            float angle = -0.42f * dt;
            Vec2 old = bullet.velocity;
            bullet.velocity = {old.x * std::cos(angle) - old.y * std::sin(angle), old.x * std::sin(angle) + old.y * std::cos(angle)};
            bullet.velocity = Normalize(bullet.velocity) * std::min(150.0f, Length(bullet.velocity) + 18 * dt);
        }
        if (!isStopped) bullet.position = bullet.position + bullet.velocity * (dt * speedScale);
        // 画面外判定を分裂より先に行い、見えない位置から子弾を生成しない。
        if (Outside(bullet.position, bullet.radius * 1.25f)) { bullet.removal = RemovalReason::OutOfBounds; continue; }
        // 親弾を先に無効にし、一度だけ子弾を生成する。
        if (bullet.motion == BulletMotion::Split && bullet.age >= 1.15f)
        {
            bullet.removal = RemovalReason::Split;
            for (int i = -3; i <= 3; ++i)
            {
                EnemyBullet child;
                child.position = bullet.position; child.velocity = Direction(270.0f + i * 10) * 115;
                child.owner = bullet.owner; // 分裂後も所有者を引き継ぎ、撃破時の削除漏れを防ぐ。
                children.push_back(child);
            }
        }
    }
    // 子弾は親弾ループの後に追加し、vector再配置による参照切れを防ぐ。
    for (const auto& child : children) if (bullets.size() < kBulletLimit) bullets.push_back(child);
}
}
