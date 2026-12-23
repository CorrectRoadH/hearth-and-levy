#pragma once
#include <windows.h>
#include <string>
#include <string_view>

namespace battle {
inline std::wstring wide(std::string_view text) {
  std::wstring result(size_t(MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0)), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), result.data(), int(result.size()));
  return result;
}
inline std::string narrow(std::wstring_view text) {
  std::string result(
      size_t(WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr)), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), result.data(), int(result.size()), nullptr, nullptr);
  return result;
}
}  // namespace battle
