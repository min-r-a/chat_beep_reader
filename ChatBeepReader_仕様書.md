1. 概要

本アプリケーションは、Windows 向けの GUI アプリケーションであり、
Twitch IRC チャットのメッセージを取得し、その文字数に応じて 20ms の電子音（サイン波）を連続再生する「疑似喋り」アプリ である。

MeCab でチャットテキストを形態素解析し、トークン（本仕様では文節扱い）ごとに 1 音分（20ms）の無音を挿入することで、自然な区切りを表現する。

Twitch からのメッセージ取得は非同期に行い、音声再生も非同期。
同時再生数の上限は 10 発話とし、上限超過時は 最も古く再生中の発話を強制停止して新しい発話の再生を開始する。

2. 対象環境

OS: Windows 10 / 11 (64bit)

言語: C++17 以降

ビルドツール: Visual Studio 2022 を想定

GUI: Win32 API（純粋な Win32 ウィンドウ + コモンコントロール）

IRC: Twitch IRC (irc.chat.twitch.tv)、TCP 接続 (SSL なし)

音声: XAudio2.9 (Windows 10 SDK)

形態素解析: MeCab + IPA辞書

設定ファイル: JSON (UTF-8), アプリケーション EXE と同一ディレクトリに配置

3. 使用ライブラリ・外部コンポーネント
3.1 XAudio2

バージョン: XAudio2.9

利用機能:

IXAudio2

IXAudio2MasteringVoice

IXAudio2SourceVoice

サンプリングレート: 48000 Hz

チャンネル: モノラル (1ch)

フォーマット:

PCM 16bit, 48000Hz, Mono (WAVEFORMATEX / WAVEFORMATPCMEX)

3.2 MeCab

使用ライブラリ: MeCab C API

関数例: mecab_new2, mecab_sparse_tostr

辞書: IPA 辞書（インストールパスは設定ファイルで指定可能とする）

入出力:

入力: UTF-8 文字列

出力: MeCab の通常テキストフォーマット

文節判定:

本仕様では「MeCab の各形態素トークンを 1 文節相当」とみなす

3.3 JSON

推奨実装: nlohmann::json 等のシングルヘッダライブラリ

JSON ファイルは UTF-8, BOM 無しで読み込む。

4. 機能要件
4.1 Twitch IRC 接続
4.1.1 接続先

ホスト: irc.chat.twitch.tv

ポート: 6667 (TCP, 平文)

接続手順（Twitch IRC 標準に準拠）：

TCP接続を確立

PASS oauth:<token>\r\n

NICK <username>\r\n

JOIN #<channel>\r\n

OAuth トークン・ユーザー名・チャンネル名は設定ファイル又は GUI で指定。

4.1.2 受信メッセージのフィルタ

受信した生テキスト行を \r\n で区切って処理。

PING メッセージに対しては PONG で応答。

解析対象:

IRC コマンドが PRIVMSG の行のみをチャットメッセージとして扱う。

Twitch 固有の prefix/tags が付いている場合:

@ から始まるタグ行（IRCv3 タグ）は最低限無視してもよい。

実装簡略化のため、以下形式に対応すれば良い：

:<prefix> PRIVMSG #<channel> :<message>

4.1.3 エンコーディング

Twitch IRC メッセージは UTF-8 とみなし、外部から受信したバイト列を UTF-8 文字列として扱う。

Windows API での処理のために MultiByteToWideChar で UTF-16 (std::wstring) へ変換してもよいが、
MeCab 入力時は UTF-8 のまま渡す。

4.2 メッセージから電子音への変換仕様
4.2.1 1 文字あたりの音声ブロック

1 ブロックの長さ: 20ms

サンプリングレート: 48000 Hz

1 ブロックあたりサンプル数: 48000 * 0.02 = 960 サンプル

波形: サイン波

式: sample[n] = A * sin(2π f * n / 48000)

振幅 A: 0.25 (16bit の場合は ±32767 * 0.25 程度にスケーリング)

基本周波数 f_base: 800 Hz

4.2.2 音程変化（±N%）

粒度: 1 メッセージ単位

1 つのチャットメッセージ＝1 発話

1 発話ごとにランダムな倍率を決定し、その発話中は一定とする。

変化幅:

ランダム係数 r を [0.88, 1.12] の一様分布から選ぶ。

実際の発話周波数: f = f_base * r

最小: 約 704 Hz

最大: 約 896 Hz

4.2.3 文字数との対応

チャットメッセージの「表示文字数」は、UTF-16 の code unit 単位で数える。

手順:

IRC から受信した UTF-8 メッセージ本文を MultiByteToWideChar で UTF-16 (wchar_t) へ変換。

得られた std::wstring の各 wchar_t を 1 文字とみなす。

制御文字や改行はスキップ（再生対象外）してもよい。

各 1 文字に対して 20ms のサイン波ブロックを 1 つ生成する。

4.3 文節区切りの無音挿入仕様
4.3.1 文節定義

本仕様では、「MeCab の各形態素トークンを 1 文節相当」とみなす。

MeCab の出力形式:

各行が 1 トークン

表層形\t品詞,品詞細分類1,...

EOS 行で終了

4.3.2 無音ブロックの挿入

フロー:

元メッセージ（UTF-8）に対して MeCab で形態素解析を実行。

出力を 1 行ずつパースし、各トークンの表層形（surface）を取得。

surface を UTF-16 へ変換し、その長さ分だけ「文字用の音声ブロック」を生成。

各トークンごとに、末尾に 1 ブロック分（20ms）の無音を追加する。

すなわち、

トークンの文字数 × 音声ブロック

＋ 文節区切り無音 1 ブロック（960 サンプルの 0 値）

例：

メッセージ：「おはようございます」

MeCab が おはよう / ござい / ます の 3 トークンを返した場合、

各トークンの文字数を n1, n2, n3 とすると、

総ブロック数 = (n1 + 1) + (n2 + 1) + (n3 + 1) ブロック
（最後の +1 も無音として扱う）

※ 精緻な日本語文節とは異なるが「簡易な文節でよい」との要件に基づき簡略化。

4.4 同時再生数と割り込み仕様

同時再生可能な発話数: 最大 10

各発話は、1 つの IXAudio2SourceVoice に対応する。

新規発話開始時の処理:

現在再生中の source voice 数をカウント。

10 未満:

新しい source voice を作成し、再生開始。

10 以上:

「最も古く再生を開始した発話」を特定。

管理用に「開始時刻（または連番ID）」を保持。

その発話の source voice を Stop() し DestroyVoice() で破棄。

新しい source voice を作成し、再生開始。

目的:

常に「新しい発話が来たこと」が耳で分かるように、

古い発話が犠牲になっても新しい発話を優先する。

4.5 非同期処理・スレッドモデル
4.5.1 スレッド構成

GUI スレッド

Win32 のメインスレッド。

ウィンドウ生成・メッセージループ。

設定画面の操作・開始/停止ボタンなど。

IRC 受信スレッド

TCP ソケットで Twitch IRC に接続し、受信ループを実行。

受信した PRIVMSG を解析してメッセージキューに投入。

音声再生管理スレッド

メッセージキューからチャットメッセージを取り出し、
音声バッファ生成 → XAudio2 SourceVoice 作成 → 再生を管理。

4.5.2 メッセージキュー

データ構造例: std::queue<ChatMessage>

保護: std::mutex + std::condition_variable

ChatMessage 構造体例:

struct ChatMessage {
    std::string raw_utf8;   // メッセージ本文（UTF-8）
    std::string user_name;  // 送信者名（任意）
    std::chrono::steady_clock::time_point received_time;
};

5. GUI 仕様（Win32）
5.1 メインウィンドウ

タイトル: Twitch Chat Beep Reader

最小構成:

接続設定エリア

接続状態表示

音量・テストボタン

ログ表示（任意）

5.2 接続設定項目

GUI 上で設定・接続ができるようにする。

入力項目:

Twitch ユーザー名 (NICK)

OAuth トークン（oauth:xxxx... の形式またはトークン本体）

チャンネル名（# なしで入力し、内部で # を付けて JOIN）

IRC サーバー（デフォルト irc.chat.twitch.tv）

ポート番号（デフォルト 6667）

ボタン:

「接続」ボタン

「切断」ボタン

表示:

接続中 / 切断 のステータスラベル

5.3 設定ファイルとの連携

アプリ起動時:

config.json を EXE と同ディレクトリから読み込み。

GUI の初期値として反映。

GUI で設定変更後:

「設定保存」ボタン押下で config.json に書き戻し。

6. 設定ファイル仕様（JSON）

例：config.json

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


mecab.rcfile / mecab.dicdir は空文字の場合、MeCab のデフォルト設定に従う。

audio の値はアプリ側で上書き禁止にしてもよいが、
CLI LLM 実装時は上記デフォルトをハードコードとして扱っても良い。

7. ログ出力仕様

出力先: コンソール標準出力 (stdout)

GUI アプリであっても、AllocConsole() によってコンソールを割り当てることを推奨。

ログレベル:

INFO: 通常の状態変化（接続成功、切断など）

WARN: 再接続などの警告

ERROR: 接続失敗、MeCab エラー、XAudio2 初期化失敗等

フォーマット（例）:

[2025-11-13 12:34:56][INFO] Connected to Twitch IRC

[2025-11-13 12:35:01][ERROR] XAudio2 Create Failed: HRESULT=0x...

8. エラー処理・再接続

IRC 接続が切れた場合:

IRC 受信スレッド側でエラーを検出しログ出力。

自動再接続は任意。
（初期バージョンでは「切断状態として GUI に表示する」のみにしてもよい）

MeCab 初期化失敗:

アプリ起動時に mecab_new2 が失敗した場合、メッセージボックスでエラーを通知し、アプリを終了。

XAudio2 初期化失敗:

同様にエラーメッセージを表示し終了。

9. 実装方針まとめ（CLI LLM 向け）

CLI LLM がコード生成する際に従うべき「決め打ち仕様」の要点をまとめる：

言語とツールチェーン

C++17 / Visual Studio / Win32 API / XAudio2.9 / MeCab C API

音声生成

48000Hz, 16bit PCM, Mono

ブロック長 20ms = 960 サンプル

サイン波 A=0.25, f = 800 * rand[0.88, 1.12] （メッセージ単位）

文節処理

MeCab で UTF-8 メッセージを解析

各トークン = 1 文節扱い

各トークン内の文字数分の音声ブロック + 1 ブロックの無音を並べる

文字数の定義

IRC 受信メッセージ本文を UTF-16 に変換し、wchar_t 1 個 = 1 文字として扱う。

同時再生制限

最大 10 発話 = 最大 10 SourceVoice

新規発話時に 10 を超える場合は最古の SourceVoice を停止・破棄

非同期構造

GUI スレッド

IRC 受信スレッド

音声再生管理スレッド

3 スレッド構成 + メッセージキュー

IRC 接続

irc.chat.twitch.tv:6667 TCP

PASS / NICK / JOIN の順でコマンド送信

PING に PONG 応答

PRIVMSG のみチャットとして処理

設定

config.json を起動時に読み込み

GUI で編集、保存可能

JSON 形式は固定（キー名は本仕様に合わせる）

ログ

コンソール出力 (stdout)

INFO/WARN/ERROR 程度の簡易レベルでよい
