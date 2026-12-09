#pragma once
#include <Arduino.h>

// ===== WiFi =====
#define WIFI_SSID "your_ssid"
#define WIFI_PASS "your_password"

// ===== 音量 =====
// 0〜255。起動時の音量 (前回の音量が保存されていれば、そちらが優先される)
#define INITIAL_VOLUME 128

// ===== 画面のレイアウト =====
// スペクトラム (周波数表示) に使う画面の高さの割合 (%)。残りの上側を、局名と曲名の大きな文字に使う。
// 文字の大きさは、局名 (最大32px) と曲名 (最大28px) を、領域に収まる最大の大きさに自動で調整する。
// 例: 33 = 下側1/3がスペクトラム / 25 = 下側1/4 (文字がさらに大きく表示できる) / 50 = 半分ずつ
#define SPECTRUM_HEIGHT_PERCENT 33

// ===== 曲名の表示 =====
// 局が送ってくる曲名の文字コードは、局によってバラバラ (UTF-8 / 韓国語の CP949 / 西ヨーロッパの Latin-1 など)。
// 自動で判定して、画面に表示できる文字コードに直す。
// 日本語用のフォントには、ハングル (韓国語の文字) がないので、ハングルの部分は、この目印に置き換える。
// 例: "WOW CCM - 하나님의 사랑" → "WOW CCM - (韓国語)"
// ハングルの部分を、何も表示しない場合は、"" にする。
#define HANGUL_LABEL "(韓国語)"

// ===== ストリームバッファ =====
// 大きいほど途切れに強いが、局を選んでから音が出るまでが長くなる。再生は、このバッファの 3/4 が溜まってから始まる。
// 32KB = 128kbps で約2秒分。
#define STREAM_BUFFER_BYTES (32 * 1024)

// ===== 局リスト =====
// 使えるのは http:// の MP3 と、AAC (ADTS 形式) のストリーム (https / HLS (m3u8) は不可)。
// 1列目: 局名 (日本語も可、UTF-8)
// 2列目: URL
// 3列目: 省略すると MP3。AAC の局には "aac" と書く (AAC+ / HE-AAC の局も "aac")。
//        radio-browser などの一覧で、形式が "AAC" や "AAC+" と書かれている局が対象。
//   AAC の注意:
//    ・AAC のデコーダーに、約85KB の内部メモリを使う (MP3 は約29KB)。AAC の局を最初に選んだときに確保する
//    ・HE-AAC (AAC+) は、AAC-LC より CPU を多く使う。途切れる場合は、その局は使わない
//    ・MP4 / M4A、LATM/LOAS、HE-AAC v2 (パラメトリックステレオ) の局は、再生できない
//    ・壊れたデータを受け取ると、ライブラリのデコーダーが異常終了する (再起動する) ことがある
// 「余裕」は tools/find_stations.py (CYD のプロジェクトにあるもの) で測った、通信の余裕の目安。
// 2.5倍に満たない局は、サーバーが遠く、途切れやすい。
static constexpr const char* station_list[][3] =
{
  {"LUXURIAMUSIC", "http://ice10.securenetsystems.net/LUXOMP3"},
  {"Aloha Joe's Tiki Radio", "http://s2.voscast.com:9120/stream"},
  {"The Jazz Groove (West)", "http://west-aac-64.streamthejazzgroove.com/stream","aac"},
  {"103.5 KISS FM WKSC Chicago", "http://stream.revma.ihrhls.com/zc849","aac"},
  {"102.7 KIIS FM Los Angeles", "http://stream.revma.ihrhls.com/zc185","aac"},
  {"96.7 KISS FM KHFI Austin", "http://stream.revma.ihrhls.com/zc1173"},
  {"102.7 KISS FM WEGR Memphis", "http://stream.revma.ihrhls.com/zc2133","aac"},
  {"Z100 WHTZ FM 100.3 New York", "http://stream.revma.ihrhls.com/zc1469","aac"},
  {"FMかほく, Ishikawa)", "http://radio.kahoku.net:8000/;"},
  {"LuxuriaMusic [AAC]", "http://ice10.securenetsystems.net/LUXOTRON","aac"},
  {"WCLK 91.9 Atlanta, GA", "http://26443.live.streamtheworld.com/WCLKFM_SC"},
  {"The Jazz Groove", "http://mp3-128.streamthejazzgroove.com/;stream.mp3?_ga=2.244100037.1386788109.1513293582-596706204.1513293582"},
                // 余裕 1.3倍 途切れやすい
  // AAC の局の書き方 (3列目に "aac"):
  // {"局名", "http://example.com:8000/stream.aac", "aac"},
};
static constexpr const size_t stations = sizeof(station_list) / sizeof(station_list[0]);
