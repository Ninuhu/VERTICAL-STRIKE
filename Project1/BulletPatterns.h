#pragma once
#include "GameData.h"
#include <random>

namespace Shooting
{
// 攻撃コンテキストは非所有参照。生成された弾はWorldの値コンテナが所有する。
/// <summary>
/// 発射に必要な情報と生成先への参照をまとめる。
/// 参照先を所有せず、攻撃の生成処理だけに使用する。
/// </summary>
struct PatternContext
{
    Vec2 origin, target; // 発射位置とこの発射時点の自機位置
    std::uint32_t owner; // 生成する弾へ引き継ぐ発射元ID
    float time; // 現在の攻撃開始からの経過秒。回転角などに使用する
    int volley; // 現在の攻撃で発射済みの斉射回数
    std::vector<EnemyBullet>& bullets; // 生成先の敵弾コンテナへの非所有参照
    std::vector<Beam>& beams; // 予告付きビームの生成先への非所有参照
    std::mt19937& random; // Worldが保持する乱数状態を共用する参照
    void Fire(Vec2 velocity, BulletMotion motion = BulletMotion::Straight, float radius = 5);
    void Fan(float angle, int count, float spread, float speed, BulletMotion motion = BulletMotion::Straight);
    void Aim(float speed, BulletMotion motion = BulletMotion::Straight, float radius = 5);
};
/// <summary>
/// 登録された攻撃パターンの選択と敵弾の移動を担当する。
/// 敵本体のHPや得点、シーン遷移は変更しない。
/// </summary>
class BulletPatterns
{
public:
    static void EmitBoss(int attackId, PatternContext& context);
    static void EmitEnemy(int attackId, float speed, PatternContext& context);
    static void Update(std::vector<EnemyBullet>& bullets, Vec2 target, float dt, bool isSlowed);
};
}
