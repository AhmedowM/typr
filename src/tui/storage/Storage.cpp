#include "Storage.hpp"

namespace typr {

Storage::Storage(std::filesystem::path dbPath) {
    auto res = openSqliteRepository(dbPath.string());
    if (res) {
        m_repo = std::move(*res);
    } else {
        m_repo = makeMemoryRepository();
    }
}

} // namespace typr
