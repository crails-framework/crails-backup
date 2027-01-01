#pragma once
#include <vector>
#include "../backup.hpp"

namespace Restic
{
  class BackupCommand : public BackupCommandBase
  {
  public:
    bool pack_path(const std::string_view key, const std::filesystem::path&) override;
    bool pack_database(const std::string& url) override;
    bool pack_metadata() override;
    bool store_backup() override;

  private:
    std::vector<std::string> sources;
  };
}
