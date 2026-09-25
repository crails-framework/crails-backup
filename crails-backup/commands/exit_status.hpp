#pragma once

enum class ExitStatus : int
{
  Success            = 0,
  MissingArguments   = 1,
  SourceNotFound     = 2,
  DatabaseDumpFailed = 3,
  StorageFailed      = 4,
  UnsupportedBackend = 5,
  TaskNotFound       = 6
};
