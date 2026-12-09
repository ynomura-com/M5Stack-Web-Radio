// Charset.h
//
// ラジオ局が送ってくる曲名 (ICY メタデータ) の文字コードを判定して、UTF-8 に変換する。
//
// 曲名の文字コードは、局によってバラバラで、何も指定がない。そのため、次の順に試す:
//   1. UTF-8 として正しい          → そのまま使う
//   2. CP949 (EUC-KR) として正しい  → 韓国語。UTF-8 に変換する
//   3. それ以外                     → Latin-1 / Windows-1252 (西ヨーロッパの文字) として、UTF-8 に変換する
//
// 2 は「2バイト目以降のすべての高位バイトが、ハングルなどの文字に対応していること」を条件にしている。
// 西ヨーロッパの文字 (é, ñ など) は、後ろに ASCII の文字が続くので、この条件を満たさず、3 になる。
// M5GFX には依存しない (パソコン上でも検証できる)。
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "Cp949Table.h"

namespace charset {

enum Encoding { kUtf8 = 0, kCp949 = 1, kLatin1 = 2 };

/// s が、UTF-8 として正しい文字列か
inline bool valid_utf8(const char* s)
{
  const uint8_t* p = (const uint8_t*)s;
  while (*p)
  {
    const uint8_t c = *p;
    size_t n;
    if (c < 0x80) { ++p; continue; }
    else if (c >= 0xC2 && c <= 0xDF) { n = 2; }
    else if (c >= 0xE0 && c <= 0xEF) { n = 3; }
    else if (c >= 0xF0 && c <= 0xF4) { n = 4; }
    else { return false; }                                  // 継続バイトの単独、C0/C1 (冗長な表現)、F5 以降
    for (size_t i = 1; i < n; ++i) { if ((p[i] & 0xC0) != 0x80) { return false; } }
    if (c == 0xE0 && p[1] < 0xA0) { return false; }         // 冗長な表現
    if (c == 0xED && p[1] >= 0xA0) { return false; }        // サロゲート (UTF-16 の予約領域)
    if (c == 0xF0 && p[1] < 0x90) { return false; }
    if (c == 0xF4 && p[1] >= 0x90) { return false; }        // U+10FFFF を超える
    p += n;
  }
  return true;
}

/// Unicode のコードポイントを UTF-8 にして out に書く。入りきらなければ何も書かず 0 を返す。戻り値: 書いたバイト数
inline size_t put_utf8(uint32_t cp, char* out, size_t room)
{
  if (cp < 0x80)         { if (room < 1) return 0; out[0] = (char)cp; return 1; }
  else if (cp < 0x800)   { if (room < 2) return 0; out[0] = (char)(0xC0 | (cp >> 6)); out[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
  else                   { if (room < 3) return 0; out[0] = (char)(0xE0 | (cp >> 12)); out[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[2] = (char)(0x80 | (cp & 0x3F)); return 3; }
}

/// CP949 の2バイト文字を Unicode にする。対応する文字がなければ 0
inline uint32_t cp949_pair(uint8_t lead, uint8_t trail)
{
  if (lead < kCp949Lead0 || lead > kCp949Lead1 || trail < kCp949Trail0 || trail > kCp949Trail1) { return 0; }
  return kCp949Table[(lead - kCp949Lead0) * kCp949Trails + (trail - kCp949Trail0)];
}

/// in が、CP949 として正しいか。末尾に、2バイト目が欠けた先頭バイトが1つだけあるのは許す (切れた文字列への備え)
inline bool valid_cp949(const char* in)
{
  const uint8_t* p = (const uint8_t*)in;
  while (*p)
  {
    if (*p < 0x80) { ++p; continue; }
    if (p[1] == 0) { return true; }                          // 末尾の、2バイト目が欠けた先頭バイト
    if (cp949_pair(p[0], p[1]) == 0) { return false; }
    p += 2;
  }
  return true;
}

/// Windows-1252 の 0x80..0x9F (Latin-1 では制御文字の領域。実際には ’ “ ” などの記号が入っていることが多い)
static const uint16_t kCp1252High[32] = {
  0x20AC, 0x0020, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x0020, 0x017D, 0x0020,
  0x0020, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x0020, 0x017E, 0x0178,
};

/// in を、文字コードを判定して UTF-8 にし、out (out_size バイト、NUL を含む) に書く。
/// 文字の途中では切らない。戻り値: 判定した文字コード
inline Encoding to_utf8(const char* in, char* out, size_t out_size)
{
  if (out_size == 0) { return kUtf8; }
  size_t o = 0;
  const size_t room_max = out_size - 1;                       // NUL の分
  Encoding enc = kUtf8;
  if (in == nullptr) { out[0] = 0; return enc; }

  if (valid_utf8(in))
  {
    for (const uint8_t* p = (const uint8_t*)in; *p; )
    {
      size_t n = (*p < 0x80) ? 1 : (*p < 0xE0) ? 2 : (*p < 0xF0) ? 3 : 4;
      if (o + n > room_max) { break; }                        // 入りきらない: 文字の途中では切らない
      memcpy(out + o, p, n);
      o += n;
      p += n;
    }
  }
  else if (valid_cp949(in))
  {
    enc = kCp949;
    const uint8_t* p = (const uint8_t*)in;
    while (*p)
    {
      uint32_t cp;
      size_t adv;
      if (*p < 0x80) { cp = *p; adv = 1; }
      else if (p[1] == 0) { break; }                          // 末尾の、欠けた先頭バイトは捨てる
      else { cp = cp949_pair(p[0], p[1]); adv = 2; }
      const size_t w = put_utf8(cp, out + o, room_max - o);
      if (w == 0) { break; }
      o += w;
      p += adv;
    }
  }
  else
  {
    enc = kLatin1;
    for (const uint8_t* p = (const uint8_t*)in; *p; ++p)
    {
      uint32_t cp = *p;
      if (cp >= 0x80 && cp <= 0x9F) { cp = kCp1252High[cp - 0x80]; }
      const size_t w = put_utf8(cp, out + o, room_max - o);
      if (w == 0) { break; }
      o += w;
    }
  }
  out[o] = 0;
  return enc;
}

// ---------------------------------------------------------------------------------------------------------
// ハングルの置き換え
//
// 日本語用のフォント (lgfxJapanGothic) には、ハングル (韓国語の文字) がなく、そのまま表示すると
// 空白や四角になってしまう。そこで、ハングルの部分を、短い目印 (例: "(韓国語)") に置き換える。
// ---------------------------------------------------------------------------------------------------------

/// コードポイントが、ハングルか
inline bool is_hangul(uint32_t cp)
{
  return (cp >= 0x1100 && cp <= 0x11FF) ||      // ハングル字母
         (cp >= 0x3130 && cp <= 0x318F) ||      // ハングル互換字母
         (cp >= 0xA960 && cp <= 0xA97F) ||      // ハングル字母拡張A
         (cp >= 0xAC00 && cp <= 0xD7FF);        // ハングル音節 / 字母拡張B
}

/// ハングルとハングルの間にあっても、ひと続きとして扱う区切り (スペース、中黒 · ・)
inline bool is_run_separator(uint32_t cp) { return cp == ' ' || cp == 0x00B7 || cp == 0x30FB; }

/// p にある UTF-8 の1文字を読む。*n に、その長さ (NUL や不正な並びでは、読める分だけ) を返す
inline uint32_t decode_utf8(const uint8_t* p, size_t* n)
{
  const uint8_t c = p[0];
  size_t len = (c < 0x80) ? 1 : (c >= 0xC2 && c <= 0xDF) ? 2 : (c >= 0xE0 && c <= 0xEF) ? 3 : (c >= 0xF0 && c <= 0xF4) ? 4 : 1;
  size_t avail = 1;
  while (avail < len && p[avail] != 0) { ++avail; }       // 途中で切れていないか
  if (avail < len) { *n = avail; return 0xFFFD; }
  *n = len;
  if (len == 1) { return c; }
  uint32_t cp = c & (0xFF >> (len + 1));
  for (size_t i = 1; i < len; ++i) { cp = (cp << 6) | (p[i] & 0x3F); }
  return cp;
}

/// UTF-8 の文字列 in から、ハングルの連続した部分 (間のスペースや中黒を含む) を、label に置き換えて out に書く。
/// label が空 (""、または nullptr) なら、ハングルの部分を取り除く。
/// 行末のスペースは取り除く。文字の途中では切らない。戻り値: ハングルを置き換えた数
inline size_t mask_hangul(const char* in, char* out, size_t out_size, const char* label)
{
  if (out_size == 0) { return 0; }
  const size_t room_max = out_size - 1;
  const size_t label_len = label ? strlen(label) : 0;
  size_t o = 0, replaced = 0;
  const uint8_t* p = (const uint8_t*)(in ? in : "");
  while (*p)
  {
    size_t n;
    const uint32_t cp = decode_utf8(p, &n);
    if (is_hangul(cp))
    {
      const uint8_t* q = p;                                // ハングルの連続 (ハングルの前後が、スペースだけで続くものも含む)
      for (;;)
      {
        size_t qn;
        const uint32_t qc = decode_utf8(q, &qn);
        if (*q != 0 && is_hangul(qc)) { q += qn; continue; }
        if (*q != 0 && is_run_separator(qc))
        {                                                  // スペースや中黒の先がハングルなら、ひと続きにする
          const uint8_t* r = q;
          for (;;)
          {
            size_t rn;
            const uint32_t rc = decode_utf8(r, &rn);
            if (*r != 0 && is_run_separator(rc)) { r += rn; continue; }
            break;
          }
          size_t hn;
          if (*r != 0 && is_hangul(decode_utf8(r, &hn))) { q = r; continue; }
        }
        break;
      }
      if (label_len > 0 && o + label_len <= room_max) { memcpy(out + o, label, label_len); o += label_len; }
      ++replaced;
      p = q;
      continue;
    }
    if (o + n > room_max) { break; }
    memcpy(out + o, p, n);
    o += n;
    p += n;
  }
  while (o > 0 && out[o - 1] == ' ') { --o; }              // 行末のスペースを取る
  out[o] = 0;
  return replaced;
}

/// 曲名 (ICY メタデータ) を、画面に表示できる UTF-8 にする。
///   1. 文字コードを判定して UTF-8 にする (UTF-8 / CP949 / Latin-1)
///   2. ハングルの部分を、hangul_label に置き換える (空なら取り除く)
inline Encoding normalize_title(const char* in, char* out, size_t out_size, const char* hangul_label)
{
  char tmp[256];
  const Encoding enc = to_utf8(in, tmp, sizeof(tmp));
  mask_hangul(tmp, out, out_size, hangul_label);
  return enc;
}

}  // namespace charset
