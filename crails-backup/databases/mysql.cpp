#include <crails/database_url.hpp>
#include <crails/logger.hpp>
#include <filesystem>
#include <sstream>
#include <cstdlib>
#include <iostream>

using namespace std;
using namespace Crails;

static string append_connection_options(const DatabaseUrl& database)
{
  ostringstream stream;

  stream << " --host=" << quoted(database.hostname);
  if (database.username.length() > 0)
    stream << " --user=" << quoted(database.username);
  if (database.port != 0)
    stream << " --port=" << database.port;
  return stream.str();
}

static void prepare_password(const DatabaseUrl& database)
{
  if (database.password.length() > 0)
    setenv("MYSQL_PWD", database.password.c_str(), true);
  else
    unsetenv("MYSQL_PWD");
}

bool dump_mysql(const DatabaseUrl& database, const filesystem::path& target)
{
  ostringstream stream;

  stream
    << "mysqldump"
    << append_connection_options(database)
    << ' ' << quoted(database.database_name)
    << '>' << target;
  prepare_password(database);
  logger << "+ " << stream.str() << Logger::endl;
  return system(stream.str().c_str()) == 0;
}

bool restore_mysql(const DatabaseUrl& database, const filesystem::path& source)
{
  ostringstream stream;

  stream
    << "mysql"
    << append_connection_options(database)
    << ' ' << quoted(database.database_name)
    << '<' << source;
  prepare_password(database);
  logger << "+ " << stream.str() << Logger::endl;
  return system(stream.str().c_str()) == 0;
}
