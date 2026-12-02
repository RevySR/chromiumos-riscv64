#include <array>
#include <cstdio>
#include <string_view>

#include "core/fxge/dib/cstretchengine_hwy.h"
#include "hwy/targets.h"

int main(int argc, char** argv) {
  if (argc != 2 || !StretchHorzSimdAvailable()) return 1;
  const std::string_view profile(argv[1]);
  const bool want_rvv = profile == "rva22v" || profile == "rva23";
  const auto supported = hwy::SupportedTargets() & HWY_TARGETS;
  if (((supported & HWY_RVV) != 0) != want_rvv) return 2;

  std::array<uint8_t, 72> src;
  for (size_t i = 0; i < src.size(); ++i)
    src[i] = static_cast<uint8_t>(19 + 37 * i);
  const auto original = src;
  const std::array<size_t, 4> bases = {0, 7, 12, 40};
  const std::array<uint8_t, 4> narrow = {0, 5, 9, 14};
  const std::array<uint8_t, 4> wide = {0, 11, 16, 30};
  const std::array<uint32_t, 4> first = {16384, 32768, 49152, 65536};
  const std::array<uint8_t, 16> expected = {
      19, 204, 96, 25, 49, 225, 108, 28, 207, 102, 31, 37, 54, 132, 52, 49};
  std::array<StretchHorzGroup, 4> groups{};
  for (size_t i = 0; i < groups.size(); ++i) {
    auto& group = groups[i];
    group.taps = (i % 2) + 1;
    group.wide = i >= 2;
    group.src_byte_base = bases[i];
    group.idx[0].fill(0xff);
    group.idx[1].fill(0xff);
    for (size_t lane = 0; lane < 4; ++lane) {
      uint8_t idx = (group.wide ? wide : narrow)[lane];
      uint32_t weight = group.taps == 2 ? first[lane] : 65536;
      group.idx[0][4 * lane] = idx;
      group.weights[0][lane] = weight;
      group.idx[1][4 * lane] = idx + 1;
      group.weights[1][lane] = 65536 - weight;
      uint32_t sum = src[bases[i] + idx] * weight +
                     src[bases[i] + idx + 1] * (65536 - weight);
      if (CStretchEngine::PixelFromFixed(sum) != expected[4 * i + lane])
        return 3;
    }
  }
  // The deliberately unaligned destination is surrounded by distinguishable
  // guard bytes. The production grayscale overload must write exactly 16 bytes.
  std::array<uint8_t, 51> output;
  for (size_t i = 0; i < output.size(); ++i)
    output[i] = static_cast<uint8_t>(0xa5 ^ i);
  auto guarded = output;
  for (size_t i = 0; i < expected.size(); ++i) guarded[17 + i] = expected[i];
  StretchHorzRunSimd(groups, src, pdfium::span(output).subspan<17, 16>());
  if (output != guarded || src != original) return 4;

  hwy::ChosenTarget wanted;
  wanted.Update(want_rvv ? HWY_RVV : HWY_EMU128);
  const auto& selected = hwy::GetChosenTarget();
  if (!selected.IsInitialized() || selected.GetIndex() != wanted.GetIndex())
    return 5;
  std::printf("%s dispatch_index=%zu narrow/wide x 1/2 taps, guards 17+18, pixels:",
              want_rvv ? "RVV" : "EMU128", selected.GetIndex());
  for (size_t i = 0; i < expected.size(); ++i) std::printf(" %u", output[17 + i]);
  std::puts("");
}
