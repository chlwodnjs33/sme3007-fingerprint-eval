#include "DatabaseLoader.h"

#include "QtConvert.h"
#include "eval/Errors.h"

DatabaseLoader::DatabaseLoader(const QString& path, fpe::NamingScheme scheme, QObject* parent)
    : QThread(parent), m_path(path), m_scheme(scheme) {}

void DatabaseLoader::run() {
    auto db = std::make_shared<fpe::Database>();
    try {
        db->scan(qpath(m_path), m_scheme);
        // 이름만 다르고 내용이 같은 영상은 서로 비교하지 않도록 해시를 계산한다
        m_duplicates = db->computeContentHashes();
        m_database = db;
    } catch (const fpe::EvalError& e) {  // 스레드 밖으로 예외를 던지면 프로그램이 끝나므로 여기서 받는다
        m_error = e.what();
    }
}
