#pragma once
#include "GameData.h"

namespace Shooting
{
// 残り回数は持たない。効果とCTの両方が0に戻れば何度でも再発動できる。
/// <summary>
/// 一つの装備枠が持つスキルと効果・CTの時計。
/// 使用回数を減らす状態は持たず、時計が尽きるたびに再使用できる。
/// </summary>
struct SkillSlot
{
    Skill skill = Skill::None; // この枠の装備。未装備はNone
    float active = 0, cooldown = 0; // 持続効果の残秒と効果終了後に進むCTの残秒
    bool CanActivate() const { return skill != Skill::None && active <= 0 && cooldown <= 0; }
    // 正の残り時間を「0秒」と表示しないよう切り上げる。HUDと再使用可否の食い違いを防ぐ。
    int RemainingSeconds() const { return static_cast<int>(std::ceil(std::max(active, cooldown))); }
};
// 装備と戦闘中の時計を分離。Resetは選択したスキルを残す。
/// <summary>
/// 2種類までの装備と独立した再使用時間を管理する。
/// 効果そのもののダメージ処理や描画には介入しない。
/// </summary>
class SkillSystem
{
public:
    void Equip(int slot, Skill skill);
    void Reset();
    void Update(float dt);
    bool TryActivate(int slot);
    bool IsActive(Skill skill) const;
    const std::array<SkillSlot, 2>& Slots() const { return _slots; }
private:
    std::array<SkillSlot, 2> _slots{}; // Space用とShift用の独立した2枠
};
}
