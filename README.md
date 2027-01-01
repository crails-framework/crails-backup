# crails-backup

A command line interface tool managing several aspects of backup management.

- [Backups](#performing-a-backup) and restores from filesystem and databases (PostgreSQL, MySQL, MongoDB)
- [Schedules](#scheduling-backups) backups using [cron](https://en.wikipedia.org/wiki/Cron)
- [Performs](#backends) either encrypted incremental backups using [restic](https://restic.net) or snapshots using `tar`.
- [Manages](#backup-retention) the lifetime of backups files.

## Installing

crails-backup uses the [build2](https://www.build2.org/) build system, and you may use this git repository as a build2 package.

We also provide an install script which should take care of everything. Just run the following command:

```
bash <(curl -s "https://raw.githubusercontent.com/crails-framework/crails-backup/master/install.sh")
```

## How to use
### Performing a backup

With crails-backup, your backups consist of a name and a list of backable resources. The latter can either be filesystem pathes, or databases represented using database URLs. The following command would create a backup named `my_wordpress` backing a mysql database and a single folder.

```
crails-backup backup \
  -n my_wordpress \
  -d 'mysql://user:password@localhost/name' \
  -f /srv/my-wordpress/wp-content 
```

A single backup can also back multiple databases or paths at once:

```
crails-backup backup \
  -n my_wordpress \
  -d 'mysql://user:password@localhost/name' \
     'postgres://user:password@localhost/name' \
  -f /srv/my-wordpress/wp-content \
     /srv/my-wordpress/wp-config.php
```

By default, backup are stored in the `/opt/crails-backup` folder. Since we named our backup `my_wordpress`, the backup archive would be found in `/opt/crails-backup/my_wordpress` folder. Each backup executed under the same name will be assigned a number, and stored in the corresponding folder: as new backups as stored, older backups are removed, according to the [retention strategy](#backup-retention) you've chosen.

The backup storage folder can be customized using the `CRAILS_BACKUP_PATH` environment variable.

### Scheduling backups

Instead of directly performing a backup, crails-backup can also be used to schedule periodic backups:

```
crails-backup add \
  -n my_wordpress \
  -d 'mysql://user:password@localhost/name' \
  -f /srv/my-wordpress/wp-content \
  -s '5 4 * *'
```

This will use the cron system service to periodically perform the backup. The periodicity can be customized using the `-s` option, by providing a [cron schedule expression](https://crontab.guru/).

If you wish to prevent further backups, you can unschedule them using the `remove` command:

```
crails-backup remove \
  -n my_wordpress
```

### Listing available backups

You may list the backups available for restore using the `list` command:

```
crails-backup list -n my_wordpress
```

This will display a list of backup ids, along as the date and time at which the backup was performed. You may then use one of the backup id to perform a restore action.

### Restoring backups

Once you've figured out which backup you want to restore, you may do so using the following command:

```
crails-backup restore -n my_wordpress --id 1
```

### Wiping backups

You can remove all the backups for a given project by using the wipe
command:

```
crails-backup wipe -n my_wordpress
```

## Storage

By default, backups are stored in the `/opt/crails-backup` folder. This
behavior can be changed by setting the `CRAILS_BACKUP_PATH` environment
variable.

The restic backend also supports storing backups on remote servers and cloud
storages (see the [restic](#restic) section).

#### Backup retention

When triggering a new backup, crails-backup also checks the available
backup and remove backups which are too old. By default, backups are
considered expired after 31 days.

You may change how long backups are kept around by setting the
`BACKUP_MAX_RETENTION` variable.

Setting `BACKUP_MAX_RETENTION` to zero will disable automatic removal
of old backups, requiring you to managing your backups manually.

#### Backup long-term retention

You may also set an option for long-term backups. Long-term retention
happens after a duration defined by the `BACKUP_LONGTERM_STARTS_AFTER`
environment variable has passed. By default, that value is of 1 day.

Once the backup are older than `BACKUP_LONGTERM_STARTS_AFTER`,
crails-backup will only keep one backup for every period of
24h. That value can be customized using the
`BACKUP_LONGTERM_PERIODICITY` environment variable.

#### Backup retention time format

The value of the environment variables used by the backup retention
system can be expressed in seconds. You may also express it as such:

```
BACKUP_MAX_RETENTION="365d" # keep backups for one year
BACKUP_LONGTERM_STARTS_AFTER="31d" # starts long-term storage after one month
BACKUP_LONGTERM_PERIODICITY="4d2h30m' # long-term storage keeps one backup every 4 days, 2 hours and 30 minutes
```

#### Using environment variables in scheduled backups

When scheduling backups using `crails-backup add`, you need to set
the environment variables in your _crontab_. Use the `crontab -e`
command and append the environment variables at the top of the file.

For instance:
```
LD_LIBRARY_PATH="/usr/local/lib"
CRAILS_BACKUP_LOG="/var/log/crails-backup.log"
CRAILS_BACKUP_PATH="/backup-store"
CRAILS_BACKUP_SERVERNAME="backup@my-server"
RESTIC_PASSWORD_FILE="/etc/crails-backup.password"
BACKUP_MAX_RETENTION="365d"
BACKUP_LONGTERM_STARTS_AFTER="31d"
BACKUP_LONGTERM_PERIODICITY="2d"
5 4 * * /usr/bin/crails-backup backup -n my_wordpress -d 'mysql://user:password@localhost/name' -f /srv/my-wordpress/wp-content #name=my_wordpress
```

## Backends

crails-backup provides two different backends:

- Encrypted, incremental backups using [restic](https://restic.net) (0.16 or newer)
- Snapshots backups using tar

If the restic command is available, the restic backend will be used by default.
Otherwise, it will fallback to the tar backend.

You may enforce the use of one or the other by using the
`CRAILS_BACKUP_BACKEND` environment variable to either `restic` or `tar`.

Note that cron uses a minimal `PATH`: if restic is installed outside of
`/usr/bin` (such as `/usr/local/bin`), set `PATH` in your crontab, or your
scheduled backups will use tar.

### Restic

Each backup name has its own restic repository. By default, it is located in
`$CRAILS_BACKUP_PATH/<name>/restic`, and you may use any restic command on it.

#### Password

restic always encrypts its repositories. Provide the password using one of
restic's environment variables: `RESTIC_PASSWORD_FILE`,
`RESTIC_PASSWORD_COMMAND` or `RESTIC_PASSWORD`. Use the same one in your
crontab.

For repositories in the default location, a password is generated in
`$CRAILS_BACKUP_PATH/.restic-password` if you do not provide one. **Keep a copy
of this file somewhere else**: if you lose the disk holding it, copies of your
repositories cannot be read. As the password lies next to the data, it does not
protect them from someone who can read both.

Remote repositories always require you to provide a password.

#### Remote storage

To store backups on a server reachable with SSH, set
`CRAILS_BACKUP_SERVERNAME` to `user@hostname`. The server does not need to run
anything but SSH, and backups are stored there in
`$CRAILS_BACKUP_PATH/<name>`. The connection must not ask for a password: use
SSH keys.

For other storages, set `CRAILS_BACKUP_REPOSITORY` to the beginning of any
[restic repository](https://restic.readthedocs.io/en/stable/030_preparing_a_new_repo.html):
the backup name is appended to it. It takes precedence over
`CRAILS_BACKUP_SERVERNAME`. For instance:

```
CRAILS_BACKUP_REPOSITORY="s3:s3.amazonaws.com/my-bucket"
AWS_ACCESS_KEY_ID="..."
AWS_SECRET_ACCESS_KEY="..."
```

With remote storage, `crails-backup list` without `-n` does not list the remote
backups.

#### Sharing a repository between servers

Servers using the same remote location and backup name share a repository. Each
one only expires its own backups, identified by hostname. If the hostname of your
server changes (as in containers), set `RESTIC_HOST` to a stable value. `list`
and `wipe` apply to the backups of every server.

#### What is backed up

restic reads files in place: permissions, ownership, modification times and
symbolic links are preserved. Symbolic links found inside a backed up folder are
saved as links, not as the files they point to.

Restoring a folder replaces it: files which are not in the backup are removed.
The backup is first restored next to the target, which therefore requires enough
free space for both.

#### Migrating from bup

The bup backend has been removed. Backups made with it are not converted, and
are left where they are: use the `bup` command to restore them. Remove
`CRAILS_BACKUP_BACKEND=bup` from your crontab if you had set it. Remote storage
now only requires SSH on the server.

### Tar
#### Compressors

The tar backend compresses the snapshot using gzip. You may use other compressors
by setting the `CRAILS_BACKUP_COMPRESSOR` environment variable. Available values
are `gzip` `bzip2` and `xz`.
