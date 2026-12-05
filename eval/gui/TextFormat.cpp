#include "TextFormat.h"

#include <QLocale>
#include <cmath>

QString TextFormat::duration(double seconds) {
    if (seconds < 0) return "-";
    const int t = static_cast<int>(seconds + 0.5);
    if (t < 60) return QString("%1초").arg(t);
    if (t < 3600) return QString("%1분 %2초").arg(t / 60).arg(t % 60);
    return QString("%1시간 %2분").arg(t / 3600).arg((t % 3600) / 60);
}

QString TextFormat::percent(double ratio, int decimals) {
    return std::isnan(ratio) ? QString("N/A") : QString::number(100.0 * ratio, 'f', decimals) + " %";
}

QString TextFormat::count(size_t n) { return QLocale(QLocale::English).toString(static_cast<qulonglong>(n)); }
