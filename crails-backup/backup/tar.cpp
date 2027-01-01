#include "tar.hpp"
#include <crails/logger.hpp>
#include <string_view>
#include <iostream>

using namespace std;
using namespace Crails;

const map<CompressionStrategy, string> TarBackup::archive_extensions{
  {GzipCompression,  "gz"},
  {Bzip2Compression, "bz2"},
  {XzCompression,    "xz"}
};

TarBackup::TarBackup(const string& name, const string& id) : BackupBase(name, id)
{
}

filesystem::path TarBackup::archive_path() const
{
  const string extension = archive_extensions.at(compression_strategy());

  return path / (id + ".tar." + extension);
}

static bool is_tar_backup(const filesystem::directory_entry& entry)
{
  return filesystem::is_regular_file(entry) && entry.path().filename().string().find(".tar.") != string::npos;
}

BackupList TarBackup::list() const
{
  BackupList list;

  filesystem::create_directories(path);
  for (const auto& entry : filesystem::directory_iterator(path))
  {
    if (is_tar_backup(entry))
    {
      filesystem::path           backup_file = entry.path();
      filesystem::file_time_type write_time  = filesystem::last_write_time(backup_file);
      string                     filename    = backup_file.stem().string();

      filename = filename.substr(0, filename.find_first_of('.'));
#if __cplusplus < 202002L || defined(CHRONO_NO_FORMAT)
      chrono::duration age = filesystem::file_time_type::clock::now() - write_time;
      list.push_back({filename, chrono::system_clock::now() - chrono::duration_cast<chrono::seconds>(age)});
#else
      list.push_back({filename, chrono::time_point_cast<chrono::system_clock::duration>(chrono::file_clock::to_sys(write_time))});
#endif
    }
  }
  BackupSortFunctor::sort(list);
  return list;
}

Metadata TarBackup::read_metadata() const
{
  ostringstream command;
  filesystem::path metadata_path("crails-backup.data");

  command << "tar -zxvf " << archive_path() << ' ' << metadata_path;
  logger << "+ " << command.str() << Logger::endl;
  if (system(command.str().c_str()) == 0)
  {
    return ::read_metadata(metadata_path);
  }
  else
    logger << "failed to extract metadata from " << archive_path() << Logger::endl;
  return Metadata();
}

bool TarBackup::wipe() const
{
  logger << "+ rm " << archive_path();
  return filesystem::remove(archive_path());
}

CompressionStrategy TarBackup::compression_strategy()
{
  const char* param = getenv("CRAILS_BACKUP_COMPRESSOR");

  if (param != nullptr)
  {
    string param_string(param);
    if (param_string == "bzip2")
      return Bzip2Compression;
    if (param_string == "xz")
      return XzCompression;
  }
  return GzipCompression;
}
