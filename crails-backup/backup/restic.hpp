#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "base.hpp"

namespace Crails { struct ExecutableCommandOutput; }

struct ResticSnapshot
{
  std::string                           id;
  std::chrono::system_clock::time_point time;
  std::vector<std::string>              paths;

  std::string short_id() const { return id.substr(0, 8); }
};

class ResticBackup : public BackupBase
{
public:
  ResticBackup(const std::string& name, const std::string& id = "");

  bool       wipe() const override;
  bool       wipe_many(const std::vector<std::string>& ids) const override;
  Metadata   read_metadata() const override;
  BackupList list() const override;

  // Only consider the snapshots made by this server. Used when expiring old backups, as several servers may share a remote repository.
  void only_this_host() { this_host_only = true; }

  bool snapshots(std::vector<ResticSnapshot>&) const;
  std::optional<ResticSnapshot> find_snapshot(const std::string& id) const;

  bool initialize_repository() const;
  std::string repository() const;
  bool uses_default_location() const;
  static std::filesystem::path metadata_path(const ResticSnapshot&);
  static std::string hostname();

  bool run(const std::vector<std::string>& arguments, Crails::ExecutableCommandOutput&) const;
  bool run(const std::vector<std::string>& arguments) const;

  static const char* tag;

private:
  bool this_host_only = false;
};
