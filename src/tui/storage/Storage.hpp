#pragma once

#include <typr.hpp>

#include <filesystem>
#include <memory>

namespace typr {

class Storage {
public:
    explicit Storage(std::filesystem::path dbPath);
    ~Storage() = default;

    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;
    Storage(Storage&&) = delete;
    Storage& operator=(Storage&&) = delete;

    std::shared_ptr<IRepository> repoPtr() const { return m_repo; }
    IRepository& repo() { return *m_repo; }
    const IRepository& repo() const { return *m_repo; }

private:
    std::shared_ptr<IRepository> m_repo;
};

} // namespace typr
