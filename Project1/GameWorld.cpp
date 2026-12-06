#include "GameWorld.h"

namespace Shooting
{
///////////////////////////////////////////////////////
/// <summary>
/// 確認用の常時無敵をMの1秒長押しで反転する。
/// 長押し後はキーを離すまで反転を抑止し、押し続けたままの連続切替を防ぐ。
/// ON状態はリトライやステージ選択でも維持し、再度の長押しまたはEXE終了で解除する。
/// </summary>
void GameWorld::UpdateInvincibilityToggle(bool isHeld, float dt)
{
    if (!isHeld)
    {
        _invincibilityHold = 0;
        _hasInvincibilityToggled = false;
        return;
    }
    // 発動済みの長押しと無効な時間幅では状態を変更しない。
    if (_hasInvincibilityToggled || dt <= 0) return;
    _invincibilityHold += dt;
    if (_invincibilityHold >= 1.0f)
    {
        _isInvincibilityEnabled = !_isInvincibilityEnabled;
        _hasInvincibilityToggled = true;
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// ステージ開始とリトライに共通する初期化を行う。
/// 装備の選択を残し、前回の戦闘オブジェクトと全ての経過時間を破棄する。
/// </summary>
void GameWorld::Start(int stage)
{
    _stage = std::clamp(stage, 0, 2);
    _score = 0; _time = 0; _scroll = 0; _spawnCycle = 0; _nextSpawn = 0; _nextId = 1;
    _player = {}; _boss = {};
    _skills.Reset(); // 装備だけはリトライでも保持する。
    _enemies.clear(); _shots.clear(); _bullets.clear(); _effects.clear(); _beams.clear(); _events.clear();
    _spawnTable = BuildSpawnTable(_stage);
    _random.seed(448 + _stage);
    Emit(Sound::StageBgm);
}
///////////////////////////////////////////////////////
/// <summary>
/// ステージを離れる際の後片付けを行う。
/// メニューへ古い敵や音声イベントを持ち越さず、資源の値コンテナを空にする。
/// </summary>
void GameWorld::LeaveStage()
{
    // メニューへ出る時点で戦闘オブジェクトを破棄する。次のStartまで
    // 見えない敵・弾・発動中スキルを保持せず、装備の選択だけを残す。
    _enemies.clear(); _shots.clear(); _bullets.clear(); _effects.clear(); _beams.clear();
    _events.clear(); _spawnTable.clear(); _boss = {}; _skills.Reset();
}
///////////////////////////////////////////////////////
/// <summary>
/// 発射に必要な自機位置と弾コンテナをひとまとめにして渡す。
/// 返す参照はこのWorldの生存中だけ有効で、所有権は移動しない。
/// </summary>
PatternContext GameWorld::Context(Vec2 position, std::uint32_t owner, float time, int volley)
{
    return {position, _player.position, owner, time, volley, _bullets, _beams, _random};
}
///////////////////////////////////////////////////////
/// <summary>
/// 今回発生した音声イベントを呼び出し側へ取り出す。
/// 内部の待ち行列も空にし、同じ音を次の更新で二重再生させない。
/// </summary>
std::vector<GameEvent> GameWorld::TakeEvents()
{
    std::vector<GameEvent> result;
    result.swap(_events);
    return result;
}
///////////////////////////////////////////////////////
/// <summary>
/// プレイ中の戦闘をdt秒だけ進める。
/// 死亡とクリアが確定している場合は拒否し、演出専用更新へ制御を任せる。
/// </summary>
void GameWorld::Update(const Input& input, float dt)
{
    // 死亡・クリア後は戦闘更新を拒否し、タイマーとHPの確定値を守る。
    if (_player.health <= 0 || IsCleared()) return;
    // 更新順序: 時計→既存効果→入力スキル→移動/武器→出現/AI→弾→衝突→削除。
    // ボムでボスが倒れた場合、この時点で残りの戦闘更新を拒否する。
    _time += dt;
    _skills.Update(dt);
    TickDown(_player.invincible, dt);
    TickDown(_player.muzzle, dt);
    AddEffectTime(dt);
    ActivateSkills(input);
    // ボムでのボス撃破も通常弾と同様に扱い、これ以降の敵更新へ進めない。
    if (IsCleared()) { Cleanup(); return; }
    _player.Move(input.movement, dt);
    _scroll += (input.movement.y < 0 ? 48.0f : 24.0f) * dt;
    UpdateWeapon(input, dt);
    UpdateSpawns();
    UpdateEnemies(dt);
    UpdateBoss(dt);
    for (auto& shot : _shots)
    {
        shot.position = shot.position + shot.velocity * dt;
        // 当たり判定半径より画像が大きいので、描画領域が完全に出てから破棄する。
        if (Outside(shot.position, shot.baseDamage == 2 ? 13.0f : 7.0f)) shot.isAlive = false;
    }
    BulletPatterns::Update(_bullets, _player.position, dt, _skills.IsActive(Skill::Slow));
    for (auto& beam : _beams) beam.age += dt;
    UpdateCollisions(dt);
    Cleanup();
}
///////////////////////////////////////////////////////
/// <summary>
/// ボス撃破後に許可された自機移動と背景だけを進める。
/// ここから敵の更新やダメージ処理は呼ばないため、クリア確定後にHPは減らない。
/// </summary>
void GameWorld::UpdateClearMovement(const Input& input, float dt)
{
    // クリア時間、敵、弾、スキル時計は触らない。移動と背景のみ継続する。
    _player.Move(input.movement, dt);
    _scroll += (input.movement.y < 0 ? 48.0f : 24.0f) * dt;
}
///////////////////////////////////////////////////////
/// <summary>
/// 通常プレイ中の爆発などの表示時間を進める。
/// 死亡やPauseでこの関数を呼ばないことで、停止中の演出時間も固定する。
/// </summary>
void GameWorld::AddEffectTime(float dt)
{
    for (auto& effect : _effects) effect.age += dt;
}
///////////////////////////////////////////////////////
/// <summary>
/// 押された枠の再使用可否を調べ、発動できた効果だけを適用する。
/// ボムの撃破は直ちに確定し、その後の戦闘を続けてよいか呼び出し元へ戻す。
/// </summary>
void GameWorld::ActivateSkills(const Input& input)
{
    for (int slot = 0; slot < 2; ++slot)
    {
        // 押下がない枠と使用不可の枠には副作用を発生させない。
        if (!input.isSkillPressed[slot] || !_skills.TryActivate(slot)) continue;
        Emit(Sound::Skill);
        Skill skill = _skills.Slots()[slot].skill;
        _effects.push_back({_player.position, 0, 0.45f, skill == Skill::Bomb ? 450.0f : 85.0f, skill == Skill::Bomb});
        // 持続スキルの効果は各更新箇所が参照するため、ここではボムの即時処理だけを行う。
        if (skill != Skill::Bomb) continue;
        // ボムは武器倍率を経由せず常に2。画面に重なる敵だけが対象。
        for (auto& enemy : _enemies)
            if (!Outside(enemy.position, kEnemies[enemy.type].radius * 1.25f)) DamageEnemy(enemy, 2);
        if (_boss.isAlive && !Outside(_boss.position, 38)) DamageBoss(2);
        if (IsCleared()) return;
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// 現在スコアの武器段階に合わせて充電と通常射撃を制御する。
/// 弾には基礎ダメージを記録し、スキルの倍率は命中処理側で適用する。
/// </summary>
void GameWorld::UpdateWeapon(const Input& input, float dt)
{
    int level = Level();
    bool canCharge = level == 2 || level == 3;
    TickDown(_player.shotWait, dt);
    if (!canCharge) { _player.charge = 0; _player.hasChargeSound = false; }
    else if (!input.isShotHeld)
    {
        _player.charge = std::min(2.0f, _player.charge + dt);
        if (_player.charge >= 2 && !_player.hasChargeSound) { Emit(Sound::Charge); _player.hasChargeSound = true; }
    }
    // チャージ弾は充電完了後の新しい押下でのみ発射する。
    bool isCharged = canCharge && input.isShotPressed && _player.charge >= 2;
    bool canFire = level >= 4 || (level == 1 ? input.isShotPressed : input.isShotHeld);
    if ((canFire && (_player.shotWait <= 0 || level == 1)) || isCharged)
    {
        constexpr std::array<float, 5> angles{90, 75, 105, 50, 130};
        int count = level <= 2 ? 1 : (level == 3 ? 3 : 5);
        for (int i = 0; i < count; ++i)
            _shots.push_back({_player.position + Vec2{0, -16}, Direction(angles[i]) * 360,
                isCharged ? 7.0f : 3.0f, isCharged ? 2 : 1, true});
        _player.shotWait = 0.16f; _player.muzzle = 0.07f;
        Emit(isCharged ? Sound::Charge : Sound::Shot);
    }
    if (canCharge && input.isShotHeld) { _player.charge = 0; _player.hasChargeSound = false; }
}
///////////////////////////////////////////////////////
/// <summary>
/// ステージ時計に達した出現データを順に消費する。
/// ボス出現時の通常敵除去と、STAGE 3の周期反復もこの入口で管理する。
/// </summary>
void GameWorld::UpdateSpawns()
{
    const auto& stage = kStages[_stage];
    // ボスは一度だけ出現させる。タイマーが出現時刻を越え続けても再生成しない。
    if (!_boss.isPresent && _time >= stage.bossTime)
    {
        _boss.isPresent = true; _boss.isAlive = true;
        _boss.health = stage.bossHealth; _boss.maxHealth = stage.bossHealth;
        _boss.attack = GetBossSequence(_stage, 1).front();
        _boss.wait = 0.5f;
        if (_stage != 2) { _enemies.clear(); _bullets.clear(); }
        Emit(Sound::BossBgm);
    }
    // STAGE 1/2はボス戦中の通常敵追加を止め、STAGE 3だけ継続する。
    if (_boss.isPresent && _stage != 2) return;
    while (_nextSpawn < _spawnTable.size() && _time >= _spawnCycle + _spawnTable[_nextSpawn].time)
    {
        const auto& spawn = _spawnTable[_nextSpawn++];
        for (int i = 0; i < spawn.count; ++i)
        {
            Enemy enemy;
            enemy.id = _nextId++; enemy.type = spawn.type; enemy.health = kEnemies[spawn.type].health;
            enemy.position = spawn.position;
            if (spawn.position.y < 0)
            {
                enemy.position.x = std::clamp(enemy.position.x + (i - (spawn.count - 1) * 0.5f) * 36, 22.0f, 378.0f);
                enemy.position.y -= i * 28;
                enemy.velocity = {0, kEnemies[spawn.type].speed};
            }
            else
            {
                enemy.position.y += i * 32;
                enemy.velocity = {spawn.position.x < 0 ? 85.0f : -85.0f, kEnemies[spawn.type].speed * 0.6f};
            }
            enemy.shotWait = 0.8f + i * 0.2f;
            _enemies.push_back(enemy);
        }
    }
    if (_stage == 2 && _nextSpawn == _spawnTable.size() && _time >= _spawnCycle + stage.bossTime)
    { _spawnCycle += stage.bossTime; _nextSpawn = 0; }
}
///////////////////////////////////////////////////////
/// <summary>
/// 生存する通常敵の移動・点滅・発射間隔を更新する。
/// 画面外への退出と撃破を区別し、取り逃した敵の所有弾は消さない。
/// </summary>
void GameWorld::UpdateEnemies(float dt)
{
    for (auto& enemy : _enemies)
    {
        // 同じ更新中に撃破が確定した敵は、移動や追加射撃の対象から除く。
        if (!enemy.isAlive) continue;
        const auto& data = kEnemies[enemy.type];
        enemy.age += dt; TickDown(enemy.flash, dt);
        Vec2 velocity = enemy.velocity;
        if (data.movement == Movement::Zigzag) velocity.x += std::cos(enemy.age * 3.2f) * 60;
        if (data.movement == Movement::Shuttle && enemy.hasEntered)
        {
            velocity.x = std::sin(enemy.age * 1.8f) * 95;
            velocity.y = data.speed * 0.55f;
        }
        enemy.position = enemy.position + velocity * dt;
        bool isOutside = Outside(enemy.position, data.radius * 1.25f);
        if (!isOutside) enemy.hasEntered = true;
        if (isOutside && (enemy.hasEntered || enemy.age > 6))
        {
            // 取り逃しでは所有弾を消さない。撃破時の削除経路と区別する。
            enemy.isAlive = false;
            continue;
        }
        // 画面へ入る前には射撃を始めず、見えない発射元からの攻撃を避ける。
        if (!enemy.hasEntered) continue;
        enemy.shotWait -= dt;
        if (enemy.shotWait <= 0)
        {
            auto context = Context(enemy.position, enemy.id);
            BulletPatterns::EmitEnemy(data.attack, data.bulletSpeed, context);
            if (data.attack == 6)
            {
                ++enemy.burstRemaining;
                if (enemy.burstRemaining < 4) enemy.shotWait = 0.12f;
                else { enemy.burstRemaining = 0; enemy.shotWait = data.shotInterval; }
            }
            else enemy.shotWait = data.shotInterval;
        }
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// ボスの往復移動と固定攻撃順を進める。
/// 待機中も位置を更新し、フェーズ変更の予約は攻撃を完走してから反映する。
/// </summary>
void GameWorld::UpdateBoss(float dt)
{
    // 出現前または撃破済みのボスへ再度処理を適用しない。
    if (!_boss.isAlive) return;
    TickDown(_boss.flash, dt);
    float minX = 48, maxX = kWidth - 48;
    _boss.position.x += _boss.direction * kStages[_stage].bossSpeed * kWidth * dt;
    // 超過量を反射するため、端に達したフレームにも停止時間が生じない。
    if (_boss.position.x > maxX) { _boss.position.x = 2 * maxX - _boss.position.x; _boss.direction = -1; }
    if (_boss.position.x < minX) { _boss.position.x = 2 * minX - _boss.position.x; _boss.direction = 1; }
    // 位置の更新後に待機を判定するため、攻撃を休んでいる間も往復を続ける。
    if (_boss.wait > 0) { TickDown(_boss.wait, dt); return; }
    _boss.attackTime += dt;
    _boss.shotWait -= dt;
    const auto& attack = GetAttack(_boss.attack);
    if (_boss.shotWait <= 0)
    {
        auto context = Context(_boss.position + Vec2{0, 30}, Boss::kOwner, _boss.attackTime, _boss.volley);
        BulletPatterns::EmitBoss(_boss.attack, context);
        ++_boss.volley;
        _boss.shotWait += attack.interval;
    }
    if (_boss.attackTime >= attack.duration)
    {
        // HP50%の瞬間にはphaseを更新済み。進行中の攻撃だけは完了させる。
        if (_boss.isPhasePending) { _boss.sequence = 0; _boss.isPhasePending = false; }
        else ++_boss.sequence;
        const auto& sequence = GetBossSequence(_stage, _boss.phase);
        _boss.sequence %= static_cast<int>(sequence.size());
        _boss.attack = sequence[_boss.sequence]; _boss.attackTime = 0;
        _boss.shotWait = 0; _boss.volley = 0; _boss.wait = 0.5f;
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// 生存している通常敵へダメージを与える。
/// 致死の場合だけ得点と爆発を発生させ、発射元IDが一致する弾を無効にする。
/// </summary>
void GameWorld::DamageEnemy(Enemy& enemy, int damage)
{
    if (!enemy.isAlive || enemy.health <= 0) return;
    enemy.health -= damage; enemy.flash = 0.08f;
    // 非致死では点滅だけを残し、撃破点や所有弾削除を発生させない。
    if (enemy.health > 0) return;
    enemy.isAlive = false; // 得点加算前に死亡を確定し、同フレームの二重撃破を拒否する。
    _score += kEnemies[enemy.type].score;
    _effects.push_back({enemy.position, 0, 0.45f, 45, false});
    RemoveOwnerBullets(enemy.id);
    Emit(Sound::Explosion);
}
///////////////////////////////////////////////////////
/// <summary>
/// ボスHPとフェーズ移行を更新し、致死ダメージでクリアを確定する。
/// 死亡済みなら何もしないため、複数の弾が重なっても撃破点は一度だけ加算する。
/// </summary>
void GameWorld::DamageBoss(int damage)
{
    // 出現前または撃破済みのボスへ再度処理を適用しない。
    if (!_boss.isAlive) return;
    _boss.health = std::max(0, _boss.health - damage); _boss.flash = 0.08f;
    if (_boss.phase == 1 && _boss.health <= _boss.maxHealth / 2)
    {
        _boss.phase = 2; _boss.isPhasePending = true;
        // 攻撃間の待機中なら中断対象の攻撃が存在しないため、次をPhase 2先頭にする。
        if (_boss.wait > 0)
        {
            _boss.sequence = 0; _boss.attack = GetBossSequence(_stage, 2).front();
            _boss.attackTime = 0; _boss.shotWait = 0; _boss.volley = 0;
            _boss.wait = 0.5f; _boss.isPhasePending = false;
        }
    }
    if (_boss.health > 0) return;
    _boss.isAlive = false;
    _score += kStages[_stage].bossScore;
    Emit(Sound::Explosion);
    // 時間はここから更新されない。クリア演出の2秒を記録に含めない。
}
///////////////////////////////////////////////////////
/// <summary>
/// 撃破された発射元が所有する敵弾だけに削除理由を付ける。
/// この場ではvectorを縮めず、衝突処理が参照中の要素を無効にしない。
/// </summary>
void GameWorld::RemoveOwnerBullets(std::uint32_t owner)
{
    for (auto& bullet : _bullets)
        if (bullet.owner == owner && bullet.IsAlive()) bullet.removal = RemovalReason::OwnerDefeated;
}
///////////////////////////////////////////////////////
/// <summary>
/// 被弾後の無敵とスキル無敵を通した場合だけHPを減らす。
/// ダメージが実際に成立したときに限り、被弾または爆発の音を通知する。
/// </summary>
void GameWorld::DamagePlayer()
{
    // 弾・本体・ビームが共用する被弾入口で追加の無敵を判定する。
    // HP、既存の無敵残秒、スキル時計は上書きせず、解除後も通常のルールへ戻せる。
    if (_player.TryDamage(_isInvincibilityEnabled || _skills.IsActive(Skill::Invincible))) Emit(_player.health > 0 ? Sound::Hurt : Sound::Explosion);
}
///////////////////////////////////////////////////////
/// <summary>
/// プレイヤー弾、レーザー、敵弾、本体接触の順に命中を確定する。
/// ボス撃破が成立したら戻り、そのフレームの後続被弾による結果の逆転を防ぐ。
/// </summary>
void GameWorld::UpdateCollisions(float dt)
{
    // 武器だけに適用する倍率。ボムはこの計算を通さず固定2ダメージにする。
    const int multiplier = _skills.IsActive(Skill::Power) ? 2 : 1;
    for (auto& shot : _shots)
    {
        // 命中済みの弾を再利用せず、同じ弾による複数回のダメージを拒否する。
        if (!shot.isAlive) continue;
        for (auto& enemy : _enemies)
        {
            if (enemy.isAlive && Hit(shot.position, shot.radius, enemy.position, kEnemies[enemy.type].radius))
            {
                shot.isAlive = false;
                DamageEnemy(enemy, shot.baseDamage * multiplier);
                break; // 通常弾もチャージ弾も最初の一体だけに当たる。
            }
        }
        if (shot.isAlive && _boss.isAlive && Hit(shot.position, shot.radius, _boss.position, 38))
        {
            shot.isAlive = false; DamageBoss(shot.baseDamage * multiplier);
            if (IsCleared()) return; // 撃破と同フレームの敵弾ダメージを防ぎ、即座に完全無敵へ移る。
        }
    }
    if (Level() == 5)
    {
        _player.laserWait -= dt;
        if (_player.laserWait <= 0)
        {
            _player.laserWait += 0.10f; // レーザーは10Hzの継続ダメージ。描画fpsに依存しない。
            for (float offset : {-18.0f, 18.0f})
            {
                float x = _player.position.x + offset;
                Enemy* nearest = nullptr;
                float nearestY = -100;
                for (auto& enemy : _enemies)
                {
                    if (enemy.isAlive && enemy.position.y < _player.position.y && enemy.position.y > nearestY &&
                        std::abs(enemy.position.x - x) < kEnemies[enemy.type].radius + 3)
                    { nearest = &enemy; nearestY = enemy.position.y; }
                }
                bool isBossInLine = _boss.isAlive && _boss.position.y < _player.position.y && std::abs(_boss.position.x - x) < 41;
                if (isBossInLine && _boss.position.y > nearestY) DamageBoss(multiplier);
                else if (nearest) DamageEnemy(*nearest, multiplier);
                if (IsCleared()) return;
            }
        }
    }
    for (auto& bullet : _bullets)
    {
        if (bullet.IsAlive() && Hit(bullet.position, bullet.radius, _player.position, 6))
        {
            DamagePlayer(); bullet.removal = RemovalReason::Hit;
            if (_player.health <= 0) return;
        }
    }
    for (const auto& enemy : _enemies)
    {
        if (enemy.isAlive && Hit(enemy.position, kEnemies[enemy.type].radius, _player.position, 6)) DamagePlayer();
        if (_player.health <= 0) return;
    }
    if (_boss.isAlive && Hit(_boss.position, 38, _player.position, 6)) DamagePlayer();
    for (const auto& beam : _beams)
        if (beam.IsActive() && std::abs(_player.position.x - beam.x) < Beam::kHalfWidth + 6) DamagePlayer();
}
///////////////////////////////////////////////////////
/// <summary>
/// 更新と衝突が終わった後に無効な要素をまとめて取り除く。
/// ループ中のvector削除を避け、各処理が持つ一時参照の有効期間を守る。
/// </summary>
void GameWorld::Cleanup()
{
    std::erase_if(_shots, [](const auto& shot) { return !shot.isAlive; });
    std::erase_if(_enemies, [](const auto& enemy) { return !enemy.isAlive; });
    std::erase_if(_bullets, [](const auto& bullet) { return !bullet.IsAlive(); });
    std::erase_if(_effects, [](const auto& effect) { return effect.age >= effect.duration; });
    std::erase_if(_beams, [](const auto& beam) { return beam.age >= Beam::kDuration; });
}
}
