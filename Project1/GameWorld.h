#pragma once
#include "BulletPatterns.h"
#include "SkillSystem.h"

namespace Shooting
{
// 戦闘の所有者。OS、描画、音声ファイルには依存せず、音はイベントとして通知する。
// 全オブジェクトを値で所有するため、敵や弾の削除で参照切れや二重解放が生じない。
/// <summary>
/// ステージ内の戦闘状態を所有し、更新・命中・撃破の順序を管理する。
/// 描画と音声の具体的な実装は外部へ任せ、結果だけを公開する。
/// </summary>
class GameWorld
{
public:
    void Start(int stage);
    void LeaveStage();
    void Update(const Input& input, float dt);
    void UpdateClearMovement(const Input& input, float dt);
    void AddEffectTime(float dt);
    // Mの1秒長押しで確認用の常時無敵を切り替える。離すまでは再切替しない。
    void UpdateInvincibilityToggle(bool isHeld, float dt);
    bool IsInvincibilityEnabled() const { return _isInvincibilityEnabled; }
    int Stage() const { return _stage; }
    int Score() const { return _score; }
    int Level() const { return WeaponLevel(_score); }
    float Time() const { return _time; }
    float Scroll() const { return _scroll; }
    bool IsCleared() const { return _boss.isPresent && !_boss.isAlive; }
    const Player& GetPlayer() const { return _player; }
    const Boss& GetBoss() const { return _boss; }
    const std::vector<Enemy>& Enemies() const { return _enemies; }
    const std::vector<PlayerBullet>& Shots() const { return _shots; }
    const std::vector<EnemyBullet>& Bullets() const { return _bullets; }
    const std::vector<Effect>& Effects() const { return _effects; }
    const std::vector<Beam>& Beams() const { return _beams; }
    SkillSystem& Skills() { return _skills; }
    const SkillSystem& Skills() const { return _skills; }
    std::vector<GameEvent> TakeEvents();
private:
    bool _isInvincibilityEnabled = false; // 通常の被弾無敵・スキル無敵とは独立した確認用状態
    float _invincibilityHold = 0; // 今回Mを押し続けている秒数
    bool _hasInvincibilityToggled = false; // 今回の長押しで既に切り替えたか
    // 描画を起動しない仕様テストだけが、境界条件の初期状態を構築するために使用する。
    friend struct GameWorldTestAccess;
    void UpdateWeapon(const Input& input, float dt);
    void UpdateSpawns();
    void UpdateEnemies(float dt);
    void UpdateBoss(float dt);
    void UpdateCollisions(float dt);
    void ActivateSkills(const Input& input);
    void DamageEnemy(Enemy& enemy, int damage);
    void DamageBoss(int damage);
    void DamagePlayer();
    void RemoveOwnerBullets(std::uint32_t owner);
    void Cleanup();
    void Emit(Sound sound) { _events.push_back({sound}); }
    PatternContext Context(Vec2 position, std::uint32_t owner, float time = 0, int volley = 0);

    int _stage = 0, _score = 0; // 選択ステージ（0～2）と今回の挑戦で獲得した得点
    float _time = 0, _scroll = 0, _spawnCycle = 0; // 戦闘経過秒、背景の累積移動量、出現表の反復開始時刻
    std::size_t _nextSpawn = 0; // 次に消費する固定出現データの添字
    std::uint32_t _nextId = 1; // 敵弾の発射元を区別するために次の通常敵へ割り当てるID
    Player _player; // 現在の自機状態を値で所有する
    Boss _boss; // ボスのHP、攻撃順、フェーズ移行予約
    SkillSystem _skills; // 2枠の装備と効果時間・CT
    std::vector<SpawnEvent> _spawnTable; // 選択ステージの固定出現表
    std::vector<Enemy> _enemies; // 現在管理している通常敵
    std::vector<PlayerBullet> _shots; // プレイヤーが発射した非貫通弾
    std::vector<EnemyBullet> _bullets; // 発射元IDと削除理由を持つ敵弾
    std::vector<Effect> _effects; // 生成した爆発・スキルの表示効果
    std::vector<Beam> _beams; // ボスの予告付きビーム
    std::vector<GameEvent> _events; // 音声層へ一度だけ渡す未処理イベント
    std::mt19937 _random{448}; // ステージ開始時に種を揃える弾幕用乱数生成器
};
}
