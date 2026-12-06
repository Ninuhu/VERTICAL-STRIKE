#pragma once
#include "GameWorld.h"
#include "RuntimePlatform.h"

namespace Shooting
{
// シーンの遷移と表示を担当する薄い制御層。戦闘ルールはGameWorldへ委譲する。
// 宣言順が寿命順: Canvas/Audioを先に破棄し、最後にDirectX本体を解放する。
/// <summary>
/// 入力に応じた画面遷移と表示の組み立てを担当する。
/// 戦闘更新を呼ぶかをシーンごとに選び、停止中の時間を進めない。
/// </summary>
class GameApplication
{
public:
    GameApplication();
    void Update(float dt);
    void Draw();
private:
    void ChangeScene(Scene scene);
    void StartStage();
    void HandleMenu();
    void DispatchEvents();
    bool IsClicked(float x, float y, float width, float height) const;
    void Button(float x, float y, float width, float height, const std::wstring& label, bool isSelected = false);
    void DrawWorld();
    void DrawHud();
    void DrawSkillHud();
    void DrawMenu();
    void DrawResult(bool isClear);
    AssetStore _assets; // 素材と保存先の基準を管理する。他のI/Oクラスより先に生成する
    HighScores _highScores; // クリア済みステージの最高得点
    AudioSystem _audio; // BGMとSEの再生資源
    Canvas _canvas; // 画像・フォントと1フレームの描画窓口
    InputSystem _input; // 前回入力を保持して押下エッジを作る入力層
    GameWorld _world; // 描画やOSに依存しない戦闘処理の所有者
    Input _frameInput; // この更新で取得した操作内容とマウス座標
    Scene _scene = Scene::Title; // 現在の画面。更新してよい処理を選ぶための状態
    int _selectedStage = 0, _selectedSlot = 0; // 選択済みステージとスキル編集中の枠
    float _sceneTime = 0, _menuTime = 0; // 状態遷移後の演出時計と表示用の連続時計。戦闘記録時間とは別
    bool _isSaveFailed = false; // 今回のクリアで記録を保存できなかったか
};
}
