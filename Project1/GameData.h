#pragma once
#include "GameTypes.h"
#include <string_view>

namespace Shooting
{
/// <summary>
/// 通常敵一種類に共通するHP・得点・移動と攻撃の調整値。
/// </summary>
struct EnemyDefinition
{
    int health, score, attack; // N01～N06の番号を保持する。
    Movement movement; // この敵が使用する移動方式
    float speed, shotInterval, bulletSpeed, radius; // 移動速度、射撃間隔秒、基本弾速、当たり判定半径
};
/// <summary>
/// ステージの時間、ボス仕様、選択画面の説明をまとめる。
/// </summary>
struct StageDefinition
{
    float expectedDuration, bossTime, bossSpeed; // 構成上の目安秒、ボス出現秒、画面幅に対する毎秒の移動比率
    int bossHealth, bossScore; // ボスの最大HPと一度だけ加算する撃破点
    const wchar_t* description; // ステージ選択画面に表示する説明
};
struct SpawnEvent { float time; int type; Vec2 position; int count; }; // 出現秒、敵定義の添字、編隊の基準位置、編隊の機数
struct AttackDefinition { int id; float duration, interval; }; // 攻撃ID、攻撃を継続する秒数、斉射間隔の秒数
extern const std::array<EnemyDefinition, 9> kEnemies;
extern const std::array<StageDefinition, 3> kStages;
extern const std::array<const wchar_t*, 4> kSkillNames;
extern const std::array<float, 4> kSkillDurations;
extern const std::array<float, 4> kSkillCooldowns;
const AttackDefinition& GetAttack(int id);
const std::vector<int>& GetBossSequence(int stage, int phase);
std::vector<SpawnEvent> BuildSpawnTable(int stage);
int WeaponLevel(int score);
}
