#include "RuntimePlatform.h"
#include <fstream>
#include <limits>
#include <cstring>

#pragma comment(lib, "dsound.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "winmm.lib")

namespace Shooting
{
///////////////////////////////////////////////////////
/// <summary>
/// 実行ファイルのフォルダを取得し、素材・保存・ログの基準位置として保持する。
/// </summary>
AssetStore::AssetStore()
{
    std::wstring executable(32768, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    executable.resize(length);
    _root = std::filesystem::path(executable).parent_path();
}
///////////////////////////////////////////////////////
/// <summary>
/// EXE直下を優先して素材を探し、互換用の候補を順に調べる。
/// 見つからなければログを残し、読み込み側が失敗を処理できる候補パスを返す。
/// </summary>
std::filesystem::path AssetStore::Resolve(const wchar_t* folder, const wchar_t* name) const
{
    // 第一候補はビルド時にコピーする出力先。残りは元テンプレート配置の互換用。
    std::array<std::filesystem::path, 4> candidates{
        _root / name, _root / L"Assets" / folder / name,
        _root.parent_path() / name, _root.parent_path() / L"Project1" / name
    };
    std::error_code error;
    for (const auto& candidate : candidates) if (std::filesystem::is_regular_file(candidate, error)) return candidate;
    Log(L"素材が見つかりません: " + candidates.front().wstring());
    return candidates.front();
}
///////////////////////////////////////////////////////
/// <summary>
/// 画像ファイルの候補パスを取得する。ファイルの所有や読込はここでは行わない。
/// </summary>
std::filesystem::path AssetStore::Image(const wchar_t* name) const { return Resolve(L"image", name); }
///////////////////////////////////////////////////////
/// <summary>
/// 音声ファイルの候補パスを取得する。作業ディレクトリへの依存を避ける。
/// </summary>
std::filesystem::path AssetStore::Audio(const wchar_t* name) const { return Resolve(L"Sound", name); }
///////////////////////////////////////////////////////
/// <summary>
/// 失敗理由をデバッガ出力とUTF-8ログへ記録する。
/// ログファイルを開けない場合でも、ゲームを異常終了させない。
/// </summary>
void AssetStore::Log(const std::wstring& message) const
{
    std::wstring line = L"[Project1] " + message + L"\n";
    OutputDebugStringW(line.c_str());
    // ログ出力不可でも例外で終了しない。UTF-8で日本語パスを記録する。
    int size = WideCharToMultiByte(CP_UTF8, 0, line.data(), static_cast<int>(line.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, line.data(), static_cast<int>(line.size()), utf8.data(), size, nullptr, nullptr);
    std::ofstream stream(_root / L"diagnostics.log", std::ios::app | std::ios::binary);
    if (stream) stream << utf8;
}
///////////////////////////////////////////////////////
/// <summary>
/// ステージ別の保存記録を読み、形式と値の範囲を検査する。
/// ファイルがない場合や破損している場合は初期値0を維持する。
/// </summary>
HighScores::HighScores(const AssetStore& assets) : _assets(assets)
{
    std::ifstream stream(_assets.Root() / L"highscores.dat");
    // 記録がまだない通常の初回起動もここを通るため、初期値のまま続行する。
    if (!stream) return;
    std::string signature; std::array<long long, 3> values{};
    if (!(stream >> signature >> values[0] >> values[1] >> values[2]) || signature != "SHOOTING448")
    { _assets.Log(L"ハイスコアの形式が不正です。0として開始します。"); return; }
    for (int i = 0; i < 3; ++i)
    {
        if (values[i] < 0 || values[i] > 1000000000) { _assets.Log(L"ハイスコアが許容範囲外です。"); return; }
    }
    for (int i = 0; i < 3; ++i) _scores[i] = static_cast<int>(values[i]);
}
///////////////////////////////////////////////////////
/// <summary>
/// クリア時の得点が既存記録を超えた場合だけ保存する。
/// 一時ファイルの確定に失敗した場合はfalseを返し、画面側へ失敗表示を任せる。
/// </summary>
bool HighScores::RecordClear(int stage, int score)
{
    // 不正なステージと更新不要の得点では、既存の保存ファイルへ書き込まない。
    if (stage < 0 || stage >= 3 || score <= _scores[stage]) return true;
    auto next = _scores; next[stage] = score;
    auto temporary = _assets.Root() / L"highscores.tmp";
    std::ofstream stream(temporary, std::ios::trunc);
    if (stream)
    {
        stream << "SHOOTING448\n" << next[0] << '\n' << next[1] << '\n' << next[2] << '\n';
        stream.flush();
    }
    bool isWritten = stream.good(); stream.close();
    // 書き込み完了後に置換する。失敗した場合に以前の記録を破損させない。
    if (!isWritten || !MoveFileExW(temporary.c_str(), (_assets.Root() / L"highscores.dat").c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    { _assets.Log(L"ハイスコア保存失敗。EXEフォルダの書き込み権限を確認してください。"); return false; }
    _scores = next;
    return true;
}
///////////////////////////////////////////////////////
/// <summary>
/// DirectSoundを準備して既存WAVを用途へ割り当てる。
/// 音声デバイスが使えなくても、無音でゲームを続行できるようにする。
/// </summary>
AudioSystem::AudioSystem(const AssetStore& assets) : _assets(assets)
{
    if (FAILED(DirectSoundCreate8(nullptr, _device.GetAddressOf(), nullptr)) ||
        FAILED(_device->SetCooperativeLevel(h_WIN, DSSCL_NORMAL)))
    { _assets.Log(L"DirectSound初期化失敗。無音で続行します。"); _device.Reset(); return; }
    const std::array<std::pair<Sound, const wchar_t*>, 10> files{{
        {Sound::Shot, L"jikidan_hit.wav"}, {Sound::Charge, L"start.wav"}, {Sound::Hurt, L"dan_hit.wav"},
        {Sound::Explosion, L"tekiki_hakai.wav"}, {Sound::Skill, L"jiki_hakai.wav"}, {Sound::Start, L"start.wav"},
        {Sound::GameOver, L"end.wav"}, {Sound::Clear, L"clear.wav"},
        {Sound::StageBgm, L"stage.wav"}, {Sound::BossBgm, L"play.wav"}
    }};
    for (const auto& [sound, name] : files) _buffers[sound] = Load(name);
}
///////////////////////////////////////////////////////
/// <summary>
/// RIFFチャンクを走査してPCM音声をバッファへ読み込む。
/// 読込失敗では空のComPtrを返し、途中生成した資源は自動で解放する。
/// </summary>
ComPtr<IDirectSoundBuffer> AudioSystem::Load(const wchar_t* name)
{
    ComPtr<IDirectSoundBuffer> buffer;
    std::ifstream stream(_assets.Audio(name), std::ios::binary);
    if (!stream) return buffer;
    char riff[4]{}, wave[4]{}; std::uint32_t riffSize = 0;
    stream.read(riff, 4); stream.read(reinterpret_cast<char*>(&riffSize), 4); stream.read(wave, 4);
    if (std::memcmp(riff, "RIFF", 4) || std::memcmp(wave, "WAVE", 4)) return buffer;
    WAVEFORMATEX format{}; std::vector<char> samples; bool hasFormat = false;
    // WAVはfmtが固定位置とは限らない。play.wavに含まれる追加チャンクも読み飛ばす。
    while (stream)
    {
        char id[4]{}; std::uint32_t size = 0;
        if (!stream.read(id, 4) || !stream.read(reinterpret_cast<char*>(&size), 4)) break;
        if (size > 64 * 1024 * 1024) break;
        if (std::memcmp(id, "fmt ", 4) == 0)
        {
            std::vector<char> bytes(size);
            if (!stream.read(bytes.data(), size) || size < 16) break;
            std::memcpy(&format, bytes.data(), std::min<std::size_t>(size, sizeof(format)));
            hasFormat = true;
        }
        else if (std::memcmp(id, "data", 4) == 0)
        {
            samples.resize(size); if (!stream.read(samples.data(), size)) { samples.clear(); break; }
        }
        else stream.seekg(size, std::ios::cur);
        if (size & 1) stream.seekg(1, std::ios::cur);
    }
    // 形式を確認できない音声データをDirectSoundへ渡さず、空の結果で失敗を通知する。
    if (!hasFormat || samples.empty() || format.wFormatTag != WAVE_FORMAT_PCM)
    { _assets.Log(std::wstring(L"対応するPCM WAVではありません: ") + name); return buffer; }
    format.cbSize = 0;
    DSBUFFERDESC description{}; description.dwSize = sizeof(description);
    description.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS;
    description.dwBufferBytes = static_cast<DWORD>(samples.size()); description.lpwfxFormat = &format;
    if (FAILED(_device->CreateSoundBuffer(&description, buffer.GetAddressOf(), nullptr)))
    { _assets.Log(std::wstring(L"音声バッファ作成失敗: ") + name); return {}; }
    void* first = nullptr; void* second = nullptr; DWORD firstSize = 0, secondSize = 0;
    if (FAILED(buffer->Lock(0, description.dwBufferBytes, &first, &firstSize, &second, &secondSize, 0))) return {};
    std::memcpy(first, samples.data(), firstSize);
    if (second) std::memcpy(second, samples.data() + firstSize, secondSize);
    buffer->Unlock(first, firstSize, second, secondSize);
    buffer->SetVolume(-800);
    return buffer;
}
///////////////////////////////////////////////////////
/// <summary>
/// BGMは前の曲を停止して切り替え、SEは空いている複製バッファで重ねて鳴らす。
/// </summary>
void AudioSystem::Play(Sound sound)
{
    auto found = _buffers.find(sound);
    if (sound == Sound::StageBgm || sound == Sound::BossBgm)
    {
        StopBgm(); _bgm = sound;
        if (found == _buffers.end() || !found->second) return;
        found->second->SetCurrentPosition(0); found->second->SetVolume(-1600);
        found->second->Play(0, 0, DSBPLAY_LOOPING); _hasBgm = true;
        return;
    }
    // 無音継続を可能にするため、使えない再生資源では何もしない。
    if (!_device || found == _buffers.end() || !found->second) return;
    // SEは複製バッファの小さなプールで重ねる。連射で毎回先頭へ戻す音切れを防ぐ。
    auto& voices = _voices[sound];
    IDirectSoundBuffer* voice = nullptr;
    for (auto& candidate : voices)
    {
        DWORD status = 0; candidate->GetStatus(&status);
        if (!(status & DSBSTATUS_PLAYING)) { voice = candidate.Get(); break; }
    }
    if (!voice && voices.size() < 6)
    {
        ComPtr<IDirectSoundBuffer> copy;
        if (SUCCEEDED(_device->DuplicateSoundBuffer(found->second.Get(), copy.GetAddressOf())))
        { voice = copy.Get(); voices.push_back(std::move(copy)); }
    }
    if (voice) { voice->SetCurrentPosition(0); voice->Play(0, 0, 0); }
}
///////////////////////////////////////////////////////
/// <summary>
/// 現在管理中のBGMを停止する。再開対象の有無も更新する。
/// </summary>
void AudioSystem::StopBgm()
{
    if (_hasBgm && _buffers[_bgm]) _buffers[_bgm]->Stop();
    _hasBgm = false;
}
///////////////////////////////////////////////////////
/// <summary>
/// Pause状態が変わったときだけBGMを停止・再開する。
/// 途中までの再生位置を保ち、残っているSEは停止する。
/// </summary>
void AudioSystem::SetPaused(bool isPaused)
{
    // 同じPause状態を毎フレーム反映せず、再生位置の不要な操作を避ける。
    if (_isPaused == isPaused) return;
    _isPaused = isPaused;
    if (_hasBgm && _buffers[_bgm])
    {
        if (isPaused) _buffers[_bgm]->Stop();
        else _buffers[_bgm]->Play(0, 0, DSBPLAY_LOOPING);
    }
    if (isPaused) for (auto& [sound, voices] : _voices) for (auto& voice : voices) voice->Stop();
}

///////////////////////////////////////////////////////
/// <summary>
/// フォント、図形用白テクスチャ、既存画像とスキルアイコンを読み込む。
/// </summary>
Canvas::Canvas(const AssetStore& assets) : _assets(assets)
{
    D3DXCreateFontW(GRAPHIC_DEV, 15, 0, FW_NORMAL, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Meiryo", _font.GetAddressOf());
    D3DXCreateFontW(GRAPHIC_DEV, 27, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Meiryo", _largeFont.GetAddressOf());
    GRAPHIC_DEV->CreateTexture(1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, _white.GetAddressOf(), nullptr);
    if (_white)
    {
        D3DLOCKED_RECT locked{};
        if (SUCCEEDED(_white->LockRect(0, &locked, nullptr, 0))) { *static_cast<DWORD*>(locked.pBits) = 0xffffffff; _white->UnlockRect(0); }
    }
    // 先頭32×32を1コマとして5姿勢を登録し、移動に合わせて横のコマを選ぶ。
    // 透明な右側余白（画像実寸256px）はアニメーションのコマに含めない。
    Load(Image::Player, L"jiki_tame_156_32.png", {0, 0, 32, 32}, 5, 5);
    Load(Image::Charge, L"jiki_tame_156_32.png", {0, 0, 32, 32}, 5, 5);
    Load(Image::Charged, L"jiki_tame_max_156_32.png", {0, 0, 32, 32}, 5, 5);
    Load(Image::Enemy, L"tekiki_96_128.png", {0, 0, 96, 128});
    Load(Image::Bullet, L"dan_100_80.png", {59, 0, 78, 19});
    Load(Image::Shot, L"greendan_9_14.png", {0, 0, 9, 14});
    Load(Image::ChargeShot, L"greendan_17_26.png", {0, 0, 17, 26});
    Load(Image::Laser, L"razordan.png", {0, 0, 8, 32});
    Load(Image::Ground, L"stage_400_3180.png", {0, 0, 400, 3180});
    Load(Image::Sky, L"sora_400_1680.png", {0, 0, 400, 1680});
    Load(Image::Explosion, L"tekiki_hakai_1280_1280.png", {0, 0, 320, 320}, 4, 16);
    Load(Image::PlayerExplosion, L"jiki_hakai_960_960.png", {0, 0, 192, 192}, 5, 25);
    // 生成したPNGは読込時に32×32へ点サンプリングし、既存機体と同じドット密度に揃える。
    // PNGの透明度を保ち、高解像度の生成画像をそのままGPUメモリへ常駐させない。
    Load(Image::SkillBomb, L"skill_bomb_pixel.png", {0, 0, 32, 32}, 1, 1, 32);
    Load(Image::SkillBarrier, L"skill_barrier_pixel.png", {0, 0, 32, 32}, 1, 1, 32);
    Load(Image::SkillSlow, L"skill_slow_pixel.png", {0, 0, 32, 32}, 1, 1, 32);
    Load(Image::SkillPower, L"skill_power_pixel.png", {0, 0, 32, 32}, 1, 1, 32);
    if (!_font || !_largeFont || !_white) _assets.Log(L"UI用フォントまたは図形テクスチャの作成失敗。");
}
///////////////////////////////////////////////////////
/// <summary>
/// ComPtrメンバーの破棄で画像とフォントを解放する。D3D本体はこの後に解放される。
/// </summary>
Canvas::~Canvas() = default;
///////////////////////////////////////////////////////
/// <summary>
/// 画像の表示元矩形とフレーム情報を登録する。
/// pixelSize指定時だけ点サンプリングで縮小し、ドット絵の輪郭と透明度を保つ。
/// </summary>
void Canvas::Load(Image image, const wchar_t* name, RECT source, int columns, int frames, int pixelSize)
{
    Texture texture; texture.source = source; texture.columns = columns; texture.frameCount = frames;
    auto path = _assets.Image(name);
    UINT size = pixelSize > 0 ? static_cast<UINT>(pixelSize) : D3DX_DEFAULT_NONPOW2;
    DWORD filter = pixelSize > 0 ? D3DX_FILTER_POINT : D3DX_FILTER_NONE;
    if (FAILED(D3DXCreateTextureFromFileExW(GRAPHIC_DEV, path.c_str(), size, size,
        1, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, filter, D3DX_FILTER_NONE, 0, nullptr, nullptr, texture.texture.GetAddressOf())))
        _assets.Log(L"画像読み込み失敗: " + path.wstring());
    _textures.emplace(image, std::move(texture));
}
///////////////////////////////////////////////////////
/// <summary>
/// クライアント領域から縦横比を維持する転送先矩形を計算する。
/// 描画とマウス座標変換で同じ矩形を使用する。
/// </summary>
RECT Canvas::Destination() const
{
    RECT client{}; GetClientRect(h_WIN, &client);
    float scale = std::min(client.right / kWidth, client.bottom / kHeight);
    LONG width = static_cast<LONG>(kWidth * scale), height = static_cast<LONG>(kHeight * scale);
    LONG left = (client.right - width) / 2, top = (client.bottom - height) / 2;
    return {left, top, left + width, top + height};
}
///////////////////////////////////////////////////////
/// <summary>
/// デバイス状態を検査して描画を開始する。
/// 喪失中はfalseを返し、復帰時にはSpriteとフォントを再通知してから描画を再開する。
/// </summary>
bool Canvas::Begin()
{
    HRESULT result = GRAPHIC_DEV->TestCooperativeLevel();
    // OS側がまだデバイスを返していない間はResetを繰り返さない。
    if (result == D3DERR_DEVICELOST) return false;
    if (result == D3DERR_DEVICENOTRESET)
    {
        if (!_isLost)
        {
            SPRITE->OnLostDevice(); if (_font) _font->OnLostDevice(); if (_largeFont) _largeFont->OnLostDevice(); _isLost = true;
        }
        GRAPHIC_PARAMETERS.BackBufferFormat = D3DFMT_UNKNOWN;
        if (FAILED(GRAPHIC_DEV->Reset(&GRAPHIC_PARAMETERS))) return false;
        SPRITE->OnResetDevice(); if (_font) _font->OnResetDevice(); if (_largeFont) _largeFont->OnResetDevice(); _isLost = false;
    }
    else if (FAILED(result)) return false;
    GRAPHIC_DEV->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff080f20, 1, 0);
    if (FAILED(GRAPHIC_DEV->BeginScene())) return false;
    if (FAILED(SPRITE->Begin(D3DXSPRITE_ALPHABLEND))) { GRAPHIC_DEV->EndScene(); return false; }
    // アイコンと既存機体のドットを線形補間でぼかさない。
    GRAPHIC_DEV->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    GRAPHIC_DEV->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    return true;
}
///////////////////////////////////////////////////////
/// <summary>
/// Sprite描画を確定し、固定解像度の画像を実ウィンドウへ転送する。
/// </summary>
void Canvas::End()
{
    SPRITE->End(); GRAPHIC_DEV->EndScene();
    RECT destination = Destination();
    GRAPHIC_DEV->Present(nullptr, &destination, nullptr, nullptr);
}
///////////////////////////////////////////////////////
/// <summary>
/// 共有の白テクスチャへ色と拡大率を与え、矩形を描く。
/// </summary>
void Canvas::Rect(float x, float y, float width, float height, D3DCOLOR color)
{
    if (!_white || width <= 0 || height <= 0) return;
    D3DXMATRIX transform;
    D3DXVECTOR2 scale(width, height), position(x, y);
    D3DXMatrixTransformation2D(&transform, nullptr, 0, &scale, nullptr, 0, &position);
    SPRITE->SetTransform(&transform); SPRITE->Draw(_white.Get(), nullptr, nullptr, nullptr, color);
}
///////////////////////////////////////////////////////
/// <summary>
/// 細い矩形帯を重ねて簡易円を描き、Sprite内で図形と画像の順序を揃える。
/// </summary>
void Canvas::Circle(Vec2 center, float radius, D3DCOLOR color)
{
    // 全描画を同じSpriteバッチに乗せ、図形と画像の前後関係を一定にする。
    constexpr int kBands = 16;
    for (int i = 0; i < kBands; ++i)
    {
        float y = -radius + (i + 0.5f) * radius * 2 / kBands;
        float half = std::sqrt(std::max(0.0f, radius * radius - y * y));
        Rect(center.x - half, center.y + y, half * 2, radius * 2 / kBands + 0.4f, color);
    }
}
///////////////////////////////////////////////////////
/// <summary>
/// Sprite変換を単位行列へ戻してから文字を描く。
/// 直前の画像の拡大や移動が文字へ引き継がれるのを防ぐ。
/// </summary>
void Canvas::Text(float x, float y, const std::wstring& text, D3DCOLOR color, bool isLarge)
{
    auto* font = isLarge ? _largeFont.Get() : _font.Get();
    if (!font) return;
    D3DXMATRIX identity; D3DXMatrixIdentity(&identity); SPRITE->SetTransform(&identity);
    RECT rectangle{static_cast<LONG>(x), static_cast<LONG>(y), 400, 480};
    font->DrawTextW(SPRITE, text.c_str(), -1, &rectangle, DT_LEFT | DT_TOP | DT_NOCLIP, color);
}
///////////////////////////////////////////////////////
/// <summary>
/// 指定フレームを画像内の矩形へ変換し、中心位置と表示サイズに合わせて描く。
/// 画像が読み込めていない場合は簡易図形で代替する。
/// </summary>
void Canvas::Sprite(Image image, Vec2 center, float width, float height, D3DCOLOR color, int frame)
{
    const auto& texture = _textures.at(image);
    if (!texture.texture) { Circle(center, std::max(width, height) * 0.4f, color); return; }
    RECT source = texture.source;
    LONG sw = source.right - source.left, sh = source.bottom - source.top;
    // 表示コマを有効範囲へ制限し、画像の余白や範囲外を参照しない。
    frame = std::clamp(frame, 0, texture.frameCount - 1);
    source.left += (frame % texture.columns) * sw; source.top += (frame / texture.columns) * sh;
    source.right = source.left + sw; source.bottom = source.top + sh;
    D3DXVECTOR2 scale(width / sw, height / sh), position(center.x - width / 2, center.y - height / 2);
    D3DXMATRIX transform; D3DXMatrixTransformation2D(&transform, nullptr, 0, &scale, nullptr, 0, &position);
    SPRITE->SetTransform(&transform); SPRITE->Draw(texture.texture.Get(), &source, nullptr, nullptr, color);
}
///////////////////////////////////////////////////////
/// <summary>
/// 背景画像を縦に2枚並べ、境界が見えないよう下方向へスクロール表示する。
/// </summary>
void Canvas::Background(float scroll, int stage)
{
    Image image = stage == 1 ? Image::Sky : Image::Ground;
    const auto& texture = _textures.at(image);
    if (!texture.texture)
    {
        Rect(0, 0, 400, 480, 0xff0b1830);
        for (int i = 0; i < 36; ++i) Rect(static_cast<float>((i * 67) % 400), std::fmod(i * 41 + scroll, 480.0f), 2, 2, 0xffb2cced);
        return;
    }
    int imageHeight = texture.source.bottom;
    float offset = std::fmod(scroll, static_cast<float>(imageHeight));
    D3DCOLOR tint = stage == 2 ? 0xffb8a5e0 : 0xffaebdcd;
    // 上端から下へ動かした2枚を敷き詰め、画像端でスクロールを途切れさせない。
    Sprite(image, {200, offset - imageHeight / 2.0f}, 400, static_cast<float>(imageHeight), tint);
    Sprite(image, {200, offset + imageHeight / 2.0f}, 400, static_cast<float>(imageHeight), tint);
    Rect(0, 0, 400, 480, 0x33060b1c);
}
///////////////////////////////////////////////////////
/// <summary>
/// キーの押下エッジとマウス入力を1更新分の値へまとめる。
/// 黒帯部分のマウス座標はUIのクリック対象に含めない。
/// </summary>
Input InputSystem::Read(const Canvas& canvas)
{
    Input input;
    key_read();
    input.hasFocus = GetForegroundWindow() == h_WIN;
    if (input.hasFocus)
    {
        input.movement = {static_cast<float>((key_on(DIK_D) || key_on(DIK_RIGHT)) - (key_on(DIK_A) || key_on(DIK_LEFT))),
            static_cast<float>((key_on(DIK_S) || key_on(DIK_DOWN)) - (key_on(DIK_W) || key_on(DIK_UP)))};
        input.isShotHeld = key_on(DIK_X); input.isShotPressed = key_touch(DIK_X);
        input.isInvincibilityHeld = key_on(DIK_M); // 長押しの時間判定と切替はWorldへ任せる
        input.isSkillPressed = {key_touch(DIK_SPACE), key_touch(DIK_LSHIFT) || key_touch(DIK_RSHIFT)};
    }
    // 他のアプリを操作している間のマウス押下をゲームのUIへ流さない。
    bool isClick = input.hasFocus && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
    input.isClick = isClick && !_oldClick; _oldClick = isClick;
    bool isCtrl = key_on(DIK_LCONTROL) || key_on(DIK_RCONTROL);
    bool isPlus = key_on(DIK_ADD) || key_on(DIK_EQUALS) || key_on(DIK_SEMICOLON);
    bool isFullscreen = input.hasFocus && isCtrl && isPlus;
    input.isFullscreenPressed = isFullscreen && !_oldFullscreen; _oldFullscreen = isFullscreen;
    POINT point{}; GetCursorPos(&point); ScreenToClient(h_WIN, &point);
    RECT dest = canvas.Destination();
    if (point.x >= dest.left && point.x < dest.right && point.y >= dest.top && point.y < dest.bottom)
        input.mouse = {(point.x - dest.left) * kWidth / (dest.right - dest.left), (point.y - dest.top) * kHeight / (dest.bottom - dest.top)};
    return input;
}
///////////////////////////////////////////////////////
/// <summary>
/// 通常の位置・サイズを保存し、ボーダーレス全画面と相互に切り替える。
/// D3Dの論理解像度や当たり判定座標は変更しない。
/// </summary>
void ToggleFullscreen()
{
    static bool isFullscreen = false;
    static WINDOWPLACEMENT previous{sizeof(WINDOWPLACEMENT)};
    static LONG_PTR style = 0;
    if (!isFullscreen)
    {
        style = GetWindowLongPtrW(h_WIN, GWL_STYLE); GetWindowPlacement(h_WIN, &previous);
        MONITORINFO monitor{sizeof(MONITORINFO)}; GetMonitorInfoW(MonitorFromWindow(h_WIN, MONITOR_DEFAULTTONEAREST), &monitor);
        SetWindowLongPtrW(h_WIN, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        SetWindowPos(h_WIN, HWND_TOP, monitor.rcMonitor.left, monitor.rcMonitor.top,
            monitor.rcMonitor.right - monitor.rcMonitor.left, monitor.rcMonitor.bottom - monitor.rcMonitor.top, SWP_FRAMECHANGED);
    }
    else
    {
        SetWindowLongPtrW(h_WIN, GWL_STYLE, style); SetWindowPlacement(h_WIN, &previous);
        SetWindowPos(h_WIN, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    isFullscreen = !isFullscreen;
    // 排他全画面へ切り替えない。D3Dの400×480座標を保ち、Presentだけを拡大する。
    InvalidateRect(h_WIN, nullptr, TRUE);
}
}

