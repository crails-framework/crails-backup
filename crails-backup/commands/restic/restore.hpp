#pragma once
#include "../restore.hpp"

class ResticBackup;
struct ResticSnapshot;

namespace Restic
{
  class RestoreCommand : public RestoreCommandBase
  {
  public:
    int restore(const std::string_view name, const std::string& id) override;

  private:
    bool restore_path(const ResticBackup&, const ResticSnapshot&, const std::filesystem::path& source, const std::filesystem::path& target);
    bool restore_database(const ResticBackup&, const ResticSnapshot&, const std::string& symbol, const std::string_view url);
    bool extract(const ResticBackup&, const ResticSnapshot&, const std::filesystem::path& source, const std::filesystem::path& destination);
  };
}
