// AudioGeneratorAACSbr.h
//
// ESP8266Audio の AudioGeneratorAAC (AAC のデコーダー) を、HE-AAC (AAC+) でも安全に使えるようにしたもの。
//
// ■ なぜ必要か
//   HE-AAC (SBR) では、デコーダーの1フレームの出力が、AAC-LC の2倍 (1チャンネルあたり 2048 サンプル) になる。
//   ところが、元の AudioGeneratorAAC の出力バッファは、AAC-LC の分 (1024 サンプル × 2ch = 4096 バイト) しかない。
//   そのまま HE-AAC を再生すると、バッファの外に書き込んでしまい、メモリが壊れる。
//   ここでは、出力バッファを、2倍の大きさ (8192 バイト) のものに差し替える。
//
// ■ メモリ
//   事前に確保するメモリ (preallocateData): kCodecBytes (= 85,396 バイト) 以上
//     入力バッファ 1600 + 出力バッファ 4096 (差し替え後は使わない) + AACDecInfo 96 + PSInfoBase 28752
//     + PSInfoSBR 50788 (HE-AAC 用。AAC-LC だけでも、デコーダーの初期化に必要) = 85,332 バイト + 余裕 64 バイト
//   出力バッファの差し替え分: 8,192 バイト (malloc)
//   (MP3 のデコーダーは 29,192 バイトなので、AAC は +56KB 多く必要)
//
// ■ 対応している形式
//   ADTS 形式の AAC-LC / HE-AAC (インターネットラジオの audio/aac, audio/aacp はほとんどこれ)。
//   MP4 / M4A、LATM/LOAS、HE-AAC v2 (パラメトリックステレオ) は非対応。
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <AudioGeneratorAAC.h>

class AudioGeneratorAACSbr : public AudioGeneratorAAC
{
public:
  /// 事前に確保しておくメモリの大きさ (バイト)
  static constexpr int kCodecBytes = 85332 + 64;
  /// 出力バッファの大きさ (int16_t の個数): HE-AAC のステレオ = 2048 サンプル × 2ch
  static constexpr int kOutSamples = 2048 * 2;

  AudioGeneratorAACSbr(void* preallocateData, int preallocateSize)
  : AudioGeneratorAAC(preallocateData, preallocateSize)
  {
    big_ = (int16_t*)malloc(kOutSamples * sizeof(int16_t));
    if (big_) { outSample = big_; }          // outSample は、基底クラスの protected なメンバー
  }

  ~AudioGeneratorAACSbr() override { free(big_); }

  /// 必要なメモリを確保できて、デコーダーを初期化できたか (false なら、使わずに delete すること)
  bool ok() const { return big_ != nullptr && hAACDecoder != nullptr; }

private:
  int16_t* big_ = nullptr;
};
