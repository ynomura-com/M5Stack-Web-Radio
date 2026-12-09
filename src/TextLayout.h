// TextLayout.h
//
// 局名と曲名を、画面の幅と高さに収まるように、文字の大きさと折り返しを決める。
// M5GFX には依存しない (文字の幅を測る関数を、呼び出し側から渡す) ので、パソコン上でも検証できる。
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace text_layout {

static constexpr size_t kLineSize = 128;     // 1行の最大バイト数 (AudioUI::meta_size と同じ)
static constexpr size_t kMaxTitleLines = 8;  // 曲名の最大行数

/// font_px の大きさのフォントで、text を描いたときの幅 (ピクセル) を返す関数
typedef int (*measure_fn)(void* ctx, int font_px, const char* text);

struct Layout
{
  int station_px = 0;                  // 局名の文字の大きさ (0: 表示しない)
  char station[kLineSize] = {0};
  int title_px = 0;                    // 曲名の文字の大きさ (0: 表示しない)
  char title[kMaxTitleLines][kLineSize] = {{0}};
  size_t title_lines = 0;
};

inline size_t utf8_len(uint8_t c)
{
  return c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
}

/// text を、maxW ピクセルに収まるように折り返す (UTF-8 の文字の途中では切らない)。
/// maxLines に入りきらない分は切り捨て、最後の行を「…」で終える (*truncated = true)。
/// 戻り値: 使った行数
inline size_t wrap(measure_fn measure, void* ctx, int font_px, const char* text, int maxW,
                   char (*lines)[kLineSize], size_t maxLines, bool* truncated)
{
  *truncated = false;
  for (size_t i = 0; i < maxLines; ++i) { lines[i][0] = 0; }
  if (maxLines == 0 || text == nullptr) { return 0; }

  size_t li = 0, len = 0;
  const uint8_t* p = (const uint8_t*)text;
  while (*p)
  {
    const size_t n = utf8_len(*p);
    char ch[5] = {0};
    size_t m = 0;
    while (m < n && p[m]) { ch[m] = (char)p[m]; ++m; }   // 途中で切れた文字列への備え
    p += m;

    if (len == 0 && m == 1 && ch[0] == ' ') { continue; }   // 行頭のスペースは入れない

    if (len + m >= kLineSize - 4)                        // 1行のバイト数の上限 (「…」の分を残す)
    {
      if (++li >= maxLines) { *truncated = true; break; }
      len = 0;
      lines[li][0] = 0;
    }
    memcpy(lines[li] + len, ch, m);
    lines[li][len + m] = 0;
    if (len > 0 && measure(ctx, font_px, lines[li]) > maxW)
    {                                                    // はみ出した
      if (m == 1 && ch[0] == ' ')
      {                                                  // はみ出したのがスペースなら、捨てて次の行へ
        size_t e = len;
        while (e > 0 && lines[li][e - 1] == ' ') { --e; }
        lines[li][e] = 0;
        if (++li >= maxLines) { *truncated = true; break; }
        len = 0;
        lines[li][0] = 0;
        continue;
      }
      const size_t total = len + m;                      // この文字を含めた長さ
      size_t cut = 0;                                    // 直前のスペースの次の位置 (0: スペースなし)
      for (size_t k = total; k > 0; --k) { if (lines[li][k - 1] == ' ') { cut = k; break; } }
      size_t end = cut;
      while (end > 0 && lines[li][end - 1] == ' ') { --end; }
      if (cut > 0 && end > 0 && cut < total)
      {                                                  // 英単語の途中: その単語ごと、次の行へ送る
        char tail[kLineSize];
        const size_t tl = total - cut;
        memcpy(tail, lines[li] + cut, tl);
        lines[li][end] = 0;
        if (++li >= maxLines) { *truncated = true; break; }
        memcpy(lines[li], tail, tl);
        lines[li][tl] = 0;
        len = tl;
        continue;
      }
      lines[li][len] = 0;                                // スペースがない (日本語など): この文字を次の行の先頭へ
      if (++li >= maxLines) { *truncated = true; break; }
      memcpy(lines[li], ch, m);
      lines[li][m] = 0;
      len = m;
      continue;
    }
    len += m;
  }

  if (*truncated)
  {                                                      // 最後の行の末尾を「…」にする (幅に収まるまで削る)
    char* last = lines[maxLines - 1];
    size_t l = strlen(last);
    char tmp[kLineSize];
    while (l > 0)
    {
      memcpy(tmp, last, l);
      memcpy(tmp + l, "\xE2\x80\xA6", 4);               // U+2026 「…」 + NUL
      if (measure(ctx, font_px, tmp) <= maxW) { memcpy(last, tmp, l + 4); break; }
      do { --l; } while (l > 0 && ((uint8_t)last[l] & 0xC0) == 0x80);
      last[l] = 0;
    }
  }

  size_t used = 0;
  for (size_t i = 0; i < maxLines; ++i)
  {
    size_t e = strlen(lines[i]);
    while (e > 0 && lines[i][e - 1] == ' ') { lines[i][--e] = 0; }   // 行末のスペースを取る
    if (lines[i][0]) { used = i + 1; }
  }
  return used;
}

/// 局名 (1行) と曲名 (複数行) の、文字の大きさと折り返しを決める。
///   W, H: 文字を表示できる領域の幅と高さ (ピクセル)
/// 大きい文字から順に試し、領域に収まる最大の大きさを選ぶ。
inline void choose(measure_fn measure, void* ctx, const char* station, const char* title,
                   int W, int H, Layout* out)
{
  static const int station_sizes[] = {32, 28, 24, 20, 16};
  static const int title_sizes[]   = {28, 24, 20, 16, 12};
  const int maxW = W - 12;                               // 左右の余白 6px ずつ
  *out = Layout();

  int remain = H;
  if (station && station[0])
  {
    for (size_t i = 0; i < sizeof(station_sizes) / sizeof(station_sizes[0]); ++i)
    {
      const int px = station_sizes[i];
      const bool last = (i + 1 == sizeof(station_sizes) / sizeof(station_sizes[0]));
      char one[1][kLineSize];
      bool trunc;
      wrap(measure, ctx, px, station, maxW, one, 1, &trunc);
      const bool fits_h = (px + 8) <= H / 2;             // 局名が領域の半分を超えないこと
      if ((!trunc && fits_h) || last)
      {
        out->station_px = px;
        memcpy(out->station, one[0], kLineSize);
        remain -= px + 8;                                // 局名の高さ + 区切り線の分
        break;
      }
    }
  }

  if (title && title[0])
  {
    for (size_t i = 0; i < sizeof(title_sizes) / sizeof(title_sizes[0]); ++i)
    {
      const int px = title_sizes[i];
      const bool last = (i + 1 == sizeof(title_sizes) / sizeof(title_sizes[0]));
      int lines_fit = remain / (px + 3);
      if (lines_fit < 1) { if (!last) { continue; } lines_fit = 1; }
      if (lines_fit > (int)kMaxTitleLines) { lines_fit = (int)kMaxTitleLines; }
      bool trunc;
      const size_t used = wrap(measure, ctx, px, title, maxW, out->title, (size_t)lines_fit, &trunc);
      if (!trunc || last)
      {
        out->title_px = px;
        out->title_lines = used;
        break;
      }
    }
  }
}

}  // namespace text_layout
