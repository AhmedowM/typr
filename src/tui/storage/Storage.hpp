#pragma once

#include <typrpp.hpp>
#include <filesystem>
#include <memory>
#include <string_view>

namespace typr {

class Storage {
public:
    explicit Storage(std::filesystem::path dbPath);
    ~Storage() = default;

    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;
    Storage(Storage&&) = delete;
    Storage& operator=(Storage&&) = delete;

    typrpp::Repository& repo() { return *m_repo; }
    const typrpp::Repository& repo() const { return *m_repo; }

private:
    std::unique_ptr<typrpp::Repository> m_repo;
};

}
