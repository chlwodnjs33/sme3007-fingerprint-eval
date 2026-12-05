// 테스트 DB 폴더를 백그라운드 스레드에서 읽는다: 파일 목록 + 모든 영상의 화소 해시(같은 영상 찾기).
//
// 영상이 수천 장이면 해시 계산에 몇 초가 걸리므로, 화면 스레드에서 하면 창이 멈춘다.
//
// [상속 + 가상 함수 재정의] EvaluationThread처럼 QThread를 상속하고 run()을 재정의한다.
#pragma once
#include <QString>
#include <QThread>
#include <memory>

#include "eval/Database.h"

class DatabaseLoader : public QThread {
    Q_OBJECT
public:
    DatabaseLoader(const QString& path, fpe::NamingScheme scheme, QObject* parent = nullptr);

    // 스레드가 끝난 뒤에 읽는다
    const QString& path() const { return m_path; }
    std::shared_ptr<fpe::Database> database() const { return m_database; }  // 실패하면 nullptr
    size_t duplicates() const { return m_duplicates; }
    const std::string& error() const { return m_error; }  // 실패 이유 (영어 원문)

protected:
    void run() override;

private:
    QString m_path;
    fpe::NamingScheme m_scheme;
    std::shared_ptr<fpe::Database> m_database;
    size_t m_duplicates = 0;
    std::string m_error;
};
