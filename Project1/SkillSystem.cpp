#include "SkillSystem.h"
namespace Shooting
{
///////////////////////////////////////////////////////
/// <summary>
/// 指定枠の装備を変更し、以前の効果時間とCTを破棄する。
/// 同じ種類をもう一方へ移す場合は重複装備を残さない。
/// </summary>
void SkillSystem::Equip(int slot, Skill skill)
{
    // 不正な枠指定では配列へ触らず、現在の装備を維持する。
    if (slot < 0 || slot >= 2) return;
    // 同じスキルの二重装備を拒否し、効果倍率やCTの曖昧さを防ぐ。
    if (skill != Skill::None && _slots[1 - slot].skill == skill) _slots[1 - slot] = {};
    _slots[slot] = {skill, 0, 0};
}
///////////////////////////////////////////////////////
/// <summary>
/// 装備種類を保ったまま、発動中時間とCTだけを初期化する。
/// </summary>
void SkillSystem::Reset() { for (auto& slot : _slots) { slot.active = 0; slot.cooldown = 0; } }
///////////////////////////////////////////////////////
/// <summary>
/// 各枠の効果とCTをdt秒進める。
/// 持続スキルは効果が尽きた時点からCTを開始し、同じ時間を二重に消費しない。
/// </summary>
void SkillSystem::Update(float dt)
{
    for (auto& slot : _slots)
    {
        // 未装備の枠には効果もCTも進める必要がない。
        if (slot.skill == Skill::None) continue;
        // 持続中はCTを同時に減らさず、効果終了時に次の時計へ切り替える。
        if (slot.active > 0)
        {
            float remaining = slot.active;
            TickDown(slot.active, dt);
            // 効果が終了した残りのフレーム時間だけCTを進める。
            if (slot.active == 0) slot.cooldown = std::max(0.0f, kSkillCooldowns[static_cast<int>(slot.skill)] - (dt - remaining));
        }
        else TickDown(slot.cooldown, dt);
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// 指定枠が使用可能なら効果またはCTを開始してtrueを返す。
/// 未装備・発動中・CT中の場合は状態を変更せずfalseを返す。
/// </summary>
bool SkillSystem::TryActivate(int index)
{
    if (index < 0 || index >= 2) return false;
    auto& slot = _slots[index];
    // 回数による拒否は行わない。CT終了後の次の押下は毎回ここを通過する。
    // 発動を拒否したときは効果時間やCTを上書きしない。
    if (!slot.CanActivate()) return false;
    int skill = static_cast<int>(slot.skill);
    slot.active = kSkillDurations[skill];
    if (slot.active == 0) slot.cooldown = kSkillCooldowns[skill];
    return true;
}
///////////////////////////////////////////////////////
/// <summary>
/// 指定した種類の効果が現在持続中かを返す。ボムは即時効果なので持続扱いにしない。
/// </summary>
bool SkillSystem::IsActive(Skill skill) const
{
    for (const auto& slot : _slots) if (slot.skill == skill && slot.active > 0) return true;
    return false;
}
///////////////////////////////////////////////////////
/// <summary>
/// 斜め移動の速さを揃え、画面内に位置を制限する。
/// 移動後の実座標から傾きフレームを決め、画面端で動かない場合を区別する。
/// </summary>
void Player::Move(Vec2 movement, float dt)
{
    float previousX = position.x;
    if (Length(movement) > 1) movement = Normalize(movement);
    position = position + movement * (180 * dt);
    position.x = std::clamp(position.x, 16.0f, kWidth - 16);
    position.y = std::clamp(position.y, 20.0f, kHeight - 18);
    // 既存シートは32px刻みで左傾き=1、正面=2、右傾き=3。
    // 実際の横移動で決めるため、上下のみの移動や画面端で停止したときは正面に戻る。
    // 描画時のキー状態を参照しないので、Pause中も姿勢が勝手に変化しない。
    spriteFrame = position.x < previousX ? 1 : (position.x > previousX ? 3 : 2);
}
///////////////////////////////////////////////////////
/// <summary>
/// 被弾できる状態ならHPを1減らし、1秒の無敵を開始する。
/// 死亡済みや無敵中は拒否し、同じフレームの重複ダメージを防ぐ。
/// </summary>
bool Player::TryDamage(bool isProtected)
{
    // 死後や無敵中の接触を無視し、HPの多重減少を防ぐ。
    if (health <= 0 || invincible > 0 || isProtected) return false;
    --health;
    invincible = 1.0f;
    return true;
}
}
