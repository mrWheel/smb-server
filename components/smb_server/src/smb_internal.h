//-- smb_server - internal declarations shared by the smb_server sources
//-- Copyright (C) 2026 Willem Aandewiel (mrWheel)
//-- This program is free software: you can redistribute it and/or modify
//-- it under the terms of the GNU General Public License as published by
//-- the Free Software Foundation, either version 3 of the License, or
//-- (at your option) any later version.
//--
//-- This program is distributed in the hope that it will be useful,
//-- but WITHOUT ANY WARRANTY; without even the implied warranty of
//-- MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//-- GNU General Public License for more details.
//--
//-- You should have received a copy of the GNU General Public License
//-- along with this program.  If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "smb_server.h"

#define SMB_SERVER_SHARE_NAME_MAX 32
#define SMB_SERVER_MOUNT_POINT_MAX 128
#define SMB_SERVER_PATH_MAX 512
#define SMB_SERVER_HANDLE_COUNT 24
//-- Hidden files kept in RAM, and the bytes kept of each.
#define SMB_HIDDEN_COUNT 16
#define SMB_HIDDEN_FILE_MAX 262144

typedef struct
{
  bool running;
  bool stop_requested;
  smb_server_config_t config;
  char share_name[SMB_SERVER_SHARE_NAME_MAX];
  char mount_point[SMB_SERVER_MOUNT_POINT_MAX];
  TaskHandle_t task_handle;
} smb_server_state_t;

typedef struct
{
  bool in_use;
  bool is_directory;
  bool is_pipe;
  bool delete_pending;
  bool discard;              //-- hidden name: writes are accepted and dropped
  int fd;
  void *dir;
  size_t hidden_index;       //-- position of a listing among the RAM files
  uint64_t smb_file_id;
  int owner_socket;          //-- connection that opened this handle; scopes release_by_socket()
  uint16_t tree_id;          //-- tree the handle was opened on; scopes release_by_tree()
  void *pipe_response;
  size_t pipe_response_length;
  size_t pipe_response_offset;
  char path[SMB_SERVER_PATH_MAX];
} smb_session_handle_t;

extern smb_server_state_t g_smb_server_state;

esp_err_t smb_protocol_run(void);
void smb_protocol_request_stop(void);

esp_err_t smb_path_utf16le_to_utf8(
  const uint8_t *utf16,
  size_t utf16_length,
  char *output,
  size_t output_size);

esp_err_t smb_path_resolve(
  const char *mount_point,
  const char *smb_path,
  char *output,
  size_t output_size);

//-- True when a segment of path below mount_point starts with a dot.
bool smb_path_is_hidden(const char *mount_point, const char *path);

//-- Writes a RAM file to the filesystem under a normal name, through a
//-- temporary one. Returns 0 or an errno value; EFBIG when not all was kept.
int smb_hidden_materialize(const char *hidden_path, const char *target_path);
void smb_hidden_rename(const char *old_path, const char *new_path);
//-- The next RAM file directly inside directory, from *index on.
bool smb_hidden_child(const char *directory, size_t *index, char *name,
                      size_t name_size, bool *is_directory, size_t *size);
bool smb_hidden_find(const char *path, bool *is_directory, size_t *size);
void smb_hidden_create(const char *path, bool is_directory);
void smb_hidden_remove(const char *path);
void smb_hidden_resize(const char *path, size_t size);
void smb_hidden_write(const char *path, uint64_t offset, const void *data, size_t length);
size_t smb_hidden_read(const char *path, uint64_t offset, void *data, size_t length);

esp_err_t smb_vfs_validate_mount_point(const char *mount_point);
int smb_vfs_open(const char *path, int flags, int mode);
int smb_vfs_close(int fd);
ssize_t smb_vfs_pread(int fd, void *buffer, size_t length, off_t offset);
ssize_t smb_vfs_pwrite(int fd, const void *buffer, size_t length, off_t offset);
int smb_vfs_ftruncate(int fd, off_t length);
int smb_vfs_fsync(int fd);
int smb_vfs_stat(const char *path, struct stat *st);
int smb_vfs_mkdir(const char *path, mode_t mode);
int smb_vfs_unlink(const char *path);
int smb_vfs_rmdir(const char *path);
int smb_vfs_rename(const char *old_path, const char *new_path);

void smb_session_reset(void);
esp_err_t smb_session_allocate_file(
  int owner_socket,
  const char *path,
  int fd,
  uint64_t *smb_file_id);
esp_err_t smb_session_allocate_directory(
  int owner_socket,
  const char *path,
  void *dir,
  uint64_t *smb_file_id);
//-- A handle without anything behind it, for a name that is never stored.
esp_err_t smb_session_allocate_discard(
  int owner_socket,
  const char *path,
  bool is_directory,
  uint64_t *smb_file_id);
esp_err_t smb_session_allocate_pipe(int owner_socket, uint64_t *smb_file_id);
esp_err_t smb_session_lookup(
  uint64_t smb_file_id,
  smb_session_handle_t **handle);
esp_err_t smb_session_release(uint64_t smb_file_id);
esp_err_t smb_session_set_tree(uint64_t smb_file_id, uint16_t tree_id);
void smb_session_release_by_socket(int owner_socket);
void smb_session_release_by_tree(int owner_socket, uint16_t tree_id);
