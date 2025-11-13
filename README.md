# ChatBeepReader

Twitch IRCチャットのメッセージを電子音（サイン波）で疑似音声化するWindows向けGUIアプリケーション

## 機能

- Twitch IRCチャットのリアルタイム取得
- 文字数に応じた電子音（20ms/文字）の生成
- MeCabによる形態素解析で自然な文節区切りを実現
- 最大10発話の同時再生対応
- メッセージごとにランダムなピッチ変動（±12%）

## 必要環境

- Windows 10/11 (64bit)
- Visual Studio 2022
- MeCab for Windows（IPA辞書付き）
- Windows 10 SDK（XAudio2.9用）

## ビルド方法

### 1. MeCabのインストール

1. [MeCab公式サイト](https://taku910.github.io/mecab/)からWindows版をダウンロード
2. デフォルト設定でインストール（C:\Program Files\MeCab）
3. IPA辞書も同時にインストール

### 2. プロジェクトのビルド

1. Visual Studio 2022で`ChatBeepReader.sln`を開く
2. 構成を`x64`に設定
3. ビルド > ソリューションのビルド

## 使い方

### 1. Twitch OAuth トークンの取得

1. [Twitch Chat OAuth Password Generator](https://twitchapps.com/tmi/)にアクセス
2. Twitchアカウントでログイン
3. 生成されたトークン（`oauth:xxx...`）をコピー

### 2. アプリケーションの起動と設定

1. `ChatBeepReader.exe`を実行
2. 以下を入力：
   - **Twitch Username**: あなたのTwitchユーザー名
   - **OAuth Token**: 取得したトークン（`oauth:xxx...`形式）
   - **Channel**: 接続したいチャンネル名（#は不要）
3. 「Connect」ボタンをクリック

### 3. 設定の保存

「Save Config」ボタンをクリックすると、設定が`config.json`に保存されます。

## 設定ファイル

`config.json`で以下の設定が可能：

```json
{
  "twitch": {
    "server": "irc.chat.twitch.tv",
    "port": 6667,
    "username": "your_username",
    "oauth_token": "oauth:xxxxxxxxxxxxxxxxxxxx",
    "channel": "your_channel"
  },
  "audio": {
    "sample_rate": 48000,
    "base_frequency": 800,
    "pitch_random_min": 0.88,
    "pitch_random_max": 1.12,
    "max_concurrent_voices": 10,
    "block_duration_ms": 20
  },
  "mecab": {
    "rcfile": "",
    "dicdir": ""
  }
}
```

## トラブルシューティング

### MeCab初期化エラー
- MeCabが正しくインストールされているか確認
- 環境変数PATHに`C:\Program Files\MeCab\bin`が含まれているか確認

### 音声が再生されない
- Windows音声デバイスが正しく設定されているか確認
- XAudio2の初期化エラーがコンソールに表示されていないか確認

### IRC接続エラー
- OAuth トークンが正しいか確認
- チャンネル名が正しいか確認（大文字小文字に注意）
- ファイアウォール/アンチウイルスがポート6667をブロックしていないか確認

## ライセンス

本プロジェクトは教育・研究目的で作成されています。