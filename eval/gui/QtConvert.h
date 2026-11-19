// 평가 엔진(std::string, UTF-8)과 Qt(QString) 사이의 변환.
#pragma once
#include <QString>

#include "eval/Util.h"

// [inline 함수] 짧은 변환 함수를 헤더에 두고 호출 비용 없이 쓴다
inline QString qs(const std::string& utf8) { return QString::fromUtf8(utf8.data(), static_cast<int>(utf8.size())); }
inline std::string us(const QString& text) { return text.toUtf8().toStdString(); }
inline fpe::fs::path qpath(const QString& text) { return fpe::toPath(us(text)); }
inline QString pathq(const fpe::fs::path& path) { return qs(fpe::toUtf8(path)); }
