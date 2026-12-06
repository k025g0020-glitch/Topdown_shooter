#include <Windows.h>
#include "KamataEngine.h"
#include "TitleScene.h"
#include "GameScene.h"
#include "MouseCursor.h"
#include "SoundManager.h"
#include "resource.h"

using namespace KamataEngine;

enum class Scene {
	kUnknown = 0,
	kTitle,
	kGame,
};

Scene scene = Scene::kUnknown;

GameScene* gameScene = nullptr;
TitleScene* titleScene = nullptr;

// アイコンを読み込む（size: 大きさ<px>）
// exe に入れたアイコン（Icon.rc）を使い、見つからなければ icon/icon.ico のファイルから読み込む
HICON LoadAppIcon(int size) {
	HICON icon = static_cast<HICON>(LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(IDI_APP_ICON), IMAGE_ICON, size, size, 0));
	if (!icon) {
		icon = static_cast<HICON>(LoadImage(nullptr, L"icon/icon.ico", IMAGE_ICON, size, size, LR_LOADFROMFILE));
	}
	return icon;
}

// ウィンドウ・タスクバーのアイコンを設定する（エクスプローラーでの exe のアイコンは Icon.rc で設定）
void SetWindowIcon() {
	HWND hwnd = WinApp::GetInstance()->GetHwnd();
	// タスクバー・Alt+Tab 用の大きいアイコン（高解像度の画面でもぼやけないよう、標準の2倍の大きさで読み込む）
	HICON bigIcon = LoadAppIcon(GetSystemMetrics(SM_CXICON) * 2);
	// タイトルバー用の小さいアイコン
	HICON smallIcon = LoadAppIcon(GetSystemMetrics(SM_CXSMICON));
	if (bigIcon) {
		SendMessage(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(bigIcon));
		// ウィンドウの種類（クラス）のアイコンも変える。タスクバーがこちらを使うことがあるため
		SetClassLongPtr(hwnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(bigIcon));
	}
	if (smallIcon) {
		SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
		SetClassLongPtr(hwnd, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(smallIcon));
	}
}

// プロトタイプ宣言
void ChangeScene();
void UpdateScene();
void DrawScene();

// シーン切り替え処理
void ChangeScene() {
	switch (scene) {
	case Scene::kTitle:
		if (titleScene->IsFinished()) {
			// シーン変更
			scene = Scene::kGame;
			// 旧シーンの解放
			delete titleScene;
			titleScene = nullptr;
			// 新シーンの生成と初期化
			gameScene = new GameScene;
			gameScene->Initialize();
		}
		break;
	case Scene::kGame:
		if (gameScene->IsFinished()) {
			// シーン変更
			scene = Scene::kTitle;
			// 旧シーンの解放
			delete gameScene;
			gameScene = nullptr;
			// 新シーンの生成と初期化
			titleScene = new TitleScene;
			titleScene->Initialize();
		}
		break;
	}
}

// 現在シーンの更新処理
void UpdateScene() {
	switch (scene) {
	case Scene::kTitle:
		titleScene->Update();
		break;
	case Scene::kGame:
		gameScene->Update();
		break;
	}
}

// 現在シーンの描画処理
void DrawScene() {
	switch (scene) {
	case Scene::kTitle:
		titleScene->Draw();
		break;
	case Scene::kGame:
		gameScene->Draw();
		break;
	}
}

// Windowsアプリでのエントリーポイント(main関数)
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
	
	// ウィンドウのタイトル
	Initialize(L"深淵ノ灯");
	SetWindowIcon();

	// ゲーム内のマウスカーソル
	MouseCursor* cursor = MouseCursor::GetInstance();
	cursor->Initialize();

	DirectXCommon* dxCommon = DirectXCommon::GetInstance();

	// BGM・効果音をすべて読み込む
	SoundManager* sound = SoundManager::GetInstance();
	sound->Initialize();

	scene = Scene::kTitle;
	titleScene = new TitleScene();
	titleScene->Initialize();

	while (true) {
		if (Update()) {
			break;
		}

		// シーン切り替え
		ChangeScene();
		// 現在シーン更新
		UpdateScene();
		// 音のフェード
		sound->Update();
		// マウスカーソル
		cursor->Update();

		// タイトルで「ゲーム終了」が選ばれたらループを抜ける
		if (scene == Scene::kTitle && titleScene && titleScene->IsExitRequested()) {
			break;
		}
		// ゲーム中のポーズ画面で「ゲーム終了」が選ばれたときも同じ
		if (scene == Scene::kGame && gameScene && gameScene->IsExitRequested()) {
			break;
		}

		dxCommon->PreDraw();

		// 現在シーンの描画
		DrawScene();
		// マウスカーソルは一番手前に描く
		cursor->Draw();

		dxCommon->PostDraw();
	}

	// エンジンを終える前に音を止める
	sound->StopAll();

	Finalize();

	delete titleScene;
	titleScene = nullptr;
	delete gameScene;
	gameScene = nullptr;

	return 0;
}
