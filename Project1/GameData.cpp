#include "GameData.h"

namespace Shooting
{
// 各行の順序はHP・撃破点・N攻撃ID・移動方式・移動速度・射撃間隔・弾速・判定半径。
// 先頭3種は共通、続く2種ずつがSTAGE 1/2/3専用。出現表のtypeから参照する。
const std::array<EnemyDefinition, 9> kEnemies{{
    {1, 50, 1, Movement::Straight, 65, 1.8f, 105, 13},
    {1, 75, 2, Movement::Zigzag, 60, 1.7f, 110, 13},
    {2, 100, 3, Movement::Shuttle, 50, 2.0f, 95, 15},
    {2, 100, 1, Movement::Zigzag, 65, 1.2f, 115, 15},
    {4, 150, 5, Movement::Shuttle, 42, 2.2f, 95, 18},
    {4, 125, 3, Movement::Zigzag, 68, 1.7f, 115, 16},
    {6, 175, 6, Movement::Shuttle, 42, 1.7f, 125, 19},
    {5, 150, 4, Movement::Zigzag, 72, 1.8f, 105, 17},
    {8, 200, 6, Movement::Shuttle, 40, 1.2f, 135, 21}
}};
// bossSpeedはピクセル速度ではなく画面幅に対する毎秒の比率。
// expectedDurationは構成の目安であり、ボス戦を打ち切る制限時間ではない。
const std::array<StageDefinition, 3> kStages{{
    {120, 96, 0.15f, 100, 1000, L"直線弾と自機狙い / BOSS 96秒"},
    {150, 120, 0.20f, 150, 1500, L"左右交差・挟撃編隊 / BOSS 120秒"},
    {180, 144, 0.25f, 200, 2000, L"多方向の連続襲撃 / BOSS 144秒"}
}};
const std::array<const wchar_t*, 4> kSkillNames{L"ボム", L"無敵", L"敵弾減速", L"ダメージ増加"};
// Skill列挙のボム・無敵・減速・威力増加と同じ順で値を対応させる。
// 持続0のボムだけは発動時にCTを開始し、残りは効果終了後に開始する。
const std::array<float, 4> kSkillDurations{0, 4, 5, 4};
const std::array<float, 4> kSkillCooldowns{5, 8, 5, 5};

///////////////////////////////////////////////////////
/// <summary>
/// 攻撃IDの継続時間と発射間隔を返す。未登録なら先頭の基本攻撃を返す。
/// </summary>
const AttackDefinition& GetAttack(int id)
{
    // 弾数・速度はBulletPatterns、攻撃時間と間隔はこの表で調整する。
    static const std::array<AttackDefinition, 11> attacks{{
        {0, 2.4f, 0.45f}, {1, 2.4f, 0.65f}, {17, 3.0f, 0.55f},
        {10, 3.0f, 0.8f}, {30, 3.0f, 0.18f}, {23, 3.2f, 0.12f},
        {21, 3.0f, 0.5f}, {22, 3.2f, 0.26f}, {24, 3.0f, 0.8f},
        {26, 3.2f, 0.8f}, {31, 3.4f, 0.36f}
    }};
    for (const auto& attack : attacks) if (attack.id == id) return attack;
    return attacks.front();
}
///////////////////////////////////////////////////////
/// <summary>
/// ステージとフェーズに対応する固定攻撃順を返す。引数は有効な選択値を前提とする。
/// </summary>
const std::vector<int>& GetBossSequence(int stage, int phase)
{
    static const std::array<std::array<std::vector<int>, 2>, 3> sequences{{
        {{{0, 1, 17}, {0, 1, 17, 10, 30}}},
        {{{0, 23, 21}, {0, 23, 21, 22, 24}}},
        {{{10, 17, 21, 22, 23, 24, 30}, {10, 17, 21, 22, 23, 24, 30, 26, 31}}}
    }};
    return sequences[stage][phase - 1];
}
///////////////////////////////////////////////////////
/// <summary>
/// ステージ専用の固定出現表を生成する。
/// 乱数を使わず時刻順に並べ、再挑戦時にも同じ構成を再生できるようにする。
/// </summary>
std::vector<SpawnEvent> BuildSpawnTable(int stage)
{
    std::vector<SpawnEvent> result;
    // STAGE 1の配置・間隔・数は従来のまま維持する。
    if (stage == 0)
    {
        for (int wave = 0; wave < 38; ++wave)
        {
            int type = wave % 5;
            Vec2 position{40.0f + static_cast<float>((wave * 67) % 290), -26};
            if (wave % 6 == 2) position = {-26, 65.0f + (wave % 4) * 30.0f};
            if (wave % 6 == 5) position = {426, 65.0f + (wave % 4) * 30.0f};
            result.push_back({2.0f + wave * 2.4f, type, position, 2 + (wave % 3)});
        }
        return result;
    }
    // 時刻は12秒ブロック内の相対秒。各段階を明示し、編隊を後から個別調整できる。
    // STAGE 2: 左右の交差→上から誘導機→片側の波→重い敵の配置という緩急。
    // 横断機は直進/ジグザグ種を使い、左右往復種が入口ですぐ反転するのを避ける。
    static const std::array<SpawnEvent, 8> kStage2Formation{{
        {0.0f, 0, {-26, 70}, 3}, {0.0f, 0, {426, 115}, 3},
        {2.2f, 5, {95, -26}, 2}, {3.3f, 1, {426, 65}, 2},
        {5.2f, 6, {295, -26}, 1}, {6.8f, 2, {200, -26}, 1},
        {8.4f, 1, {-26, 105}, 2}, {9.6f, 5, {220, -26}, 2}
    }};
    // STAGE 3: 左右同時出現に上方の追従/連射機を重ねる。
    // 3方向を同時に塞ぎ続けず、ブロック末尾に短い立て直し時間を残す。
    static const std::array<SpawnEvent, 12> kStage3Formation{{
        {0.0f, 1, {-26, 65}, 2}, {0.0f, 1, {426, 105}, 2},
        {1.2f, 7, {85, -26}, 2}, {1.9f, 7, {315, -26}, 2},
        {3.2f, 8, {150, -26}, 1}, {3.8f, 2, {270, -26}, 1},
        {5.0f, 7, {-26, 80}, 2}, {5.6f, 0, {426, 135}, 2},
        {6.8f, 8, {285, -26}, 2}, {7.6f, 2, {100, -26}, 2},
        {9.3f, 1, {-26, 100}, 2}, {10.3f, 7, {220, -26}, 2}
    }};
    auto appendBlocks = [&result](const auto& formation, int blocks, float start)
    {
        for (int block = 0; block < blocks; ++block)
        {
            for (auto spawn : formation)
            {
                spawn.time += start + block * 12.0f;
                // 左右反転もブロック番号で決定する固定配置。ランダムにはしない。
                if (block % 2 != 0) spawn.position.x = kWidth - spawn.position.x;
                result.push_back(spawn);
            }
        }
    };
    if (stage == 1) appendBlocks(kStage2Formation, 10, 2.0f);
    else appendBlocks(kStage3Formation, 12, 1.0f);
    // 同時出現の順序は維持し、時間順に消費するスポーナーの契約を満たす。
    std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.time < b.time; });
    return result;
}
///////////////////////////////////////////////////////
/// <summary>
/// 現在スコアが達した最大の段階を返す。武器レベルの別保存による不整合を避ける。
/// </summary>
int WeaponLevel(int score)
{
    constexpr std::array<int, 5> thresholds{0, 750, 2000, 4000, 8000};
    int level = 1;
    for (int i = 1; i < 5; ++i) if (score >= thresholds[i]) level = i + 1;
    return level;
}
}
