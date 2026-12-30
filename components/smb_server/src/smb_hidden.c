//-- smb_server - hidden files that live in RAM only
//-- Copyright (C) 2026 Willem Aandewiel (mrWheel)
//-- SPDX-License-Identifier: GPL-3.0-or-later
//--
//-- macOS writes "._name" files, closes them and opens them again, and fails
//-- the copy when they are gone. With discard_hidden_files they are kept
//-- here: a small set, the least recently used one making room, never on the
//-- filesystem. Data past the per-file limit is counted but not kept.

#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"

#include "smb_internal.h"

typedef struct
{
  bool used;
  bool is_directory;
  uint32_t stamp;
  size_t size;
  size_t capacity;
  uint8_t *data;
  char path[SMB_SERVER_PATH_MAX];
} smb_hidden_entry_t;

static smb_hidden_entry_t *s_entries;
static uint32_t s_stamp;
static SemaphoreHandle_t s_mutex;

static void *smb_hidden_realloc(void *block, size_t size)
{
  void *grown = NULL;

#if CONFIG_SPIRAM
  grown = heap_caps_realloc(block, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif

  return (grown != NULL) ? grown : realloc(block, size);
}

static bool smb_hidden_lock(void)
{
  if (s_mutex == NULL)
  {
    s_mutex = xSemaphoreCreateMutex();
  }

  if (s_mutex == NULL || xSemaphoreTake(s_mutex, portMAX_DELAY) != pdTRUE)
  {
    return false;
  }

  if (s_entries == NULL)
  {
    size_t bytes = SMB_HIDDEN_COUNT * sizeof(smb_hidden_entry_t);
    s_entries = smb_hidden_realloc(NULL, bytes);

    if (s_entries == NULL)
    {
      xSemaphoreGive(s_mutex);
      return false;
    }

    memset(s_entries, 0, bytes);
  }

  return true;
}

static smb_hidden_entry_t *smb_hidden_find_locked(const char *path)
{
  for (size_t index = 0; index < SMB_HIDDEN_COUNT; index++)
  {
    if (s_entries[index].used && strcmp(s_entries[index].path, path) == 0)
    {
      s_entries[index].stamp = ++s_stamp;
      return &s_entries[index];
    }
  }

  return NULL;
}

//-- Sets the size, keeping as much of it as the limit and the heap allow.
//-- New bytes read as zero.
static void smb_hidden_resize_locked(smb_hidden_entry_t *entry, size_t size)
{
  size_t keep = size < SMB_HIDDEN_FILE_MAX ? size : SMB_HIDDEN_FILE_MAX;

  if (keep > entry->capacity)
  {
    uint8_t *grown = smb_hidden_realloc(entry->data, keep);

    if (grown != NULL)
    {
      memset(grown + entry->capacity, 0, keep - entry->capacity);
      entry->data = grown;
      entry->capacity = keep;
    }
  }

  if (size < entry->size && size < entry->capacity)
  {
    memset(entry->data + size, 0, entry->capacity - size);
  }

  entry->size = size;
}

bool smb_hidden_find(const char *path, bool *is_directory, size_t *size)
{
  if (!smb_hidden_lock())
  {
    return false;
  }

  smb_hidden_entry_t *entry = smb_hidden_find_locked(path);

  if (entry != NULL)
  {
    *is_directory = entry->is_directory;
    *size = entry->size;
  }

  xSemaphoreGive(s_mutex);
  return entry != NULL;
}

void smb_hidden_create(const char *path, bool is_directory)
{
  if (!smb_hidden_lock())
  {
    return;
  }

  smb_hidden_entry_t *entry = smb_hidden_find_locked(path);

  if (entry == NULL)
  {
    entry = &s_entries[0];

    for (size_t index = 0; index < SMB_HIDDEN_COUNT; index++)
    {
      if (!s_entries[index].used)
      {
        entry = &s_entries[index];
        break;
      }

      if (s_entries[index].stamp < entry->stamp)
      {
        entry = &s_entries[index];
      }
    }
  }

  free(entry->data);
  memset(entry, 0, sizeof(*entry));
  entry->used = true;
  entry->is_directory = is_directory;
  entry->stamp = ++s_stamp;
  strlcpy(entry->path, path, sizeof(entry->path));
  xSemaphoreGive(s_mutex);
}

void smb_hidden_remove(const char *path)
{
  if (!smb_hidden_lock())
  {
    return;
  }

  smb_hidden_entry_t *entry = smb_hidden_find_locked(path);

  if (entry != NULL)
  {
    free(entry->data);
    memset(entry, 0, sizeof(*entry));
  }

  xSemaphoreGive(s_mutex);
}

void smb_hidden_resize(const char *path, size_t size)
{
  if (!smb_hidden_lock())
  {
    return;
  }

  smb_hidden_entry_t *entry = smb_hidden_find_locked(path);

  if (entry != NULL)
  {
    smb_hidden_resize_locked(entry, size);
  }

  xSemaphoreGive(s_mutex);
}

void smb_hidden_write(const char *path, uint64_t offset, const void *data, size_t length)
{
  if (!smb_hidden_lock())
  {
    return;
  }

  smb_hidden_entry_t *entry = smb_hidden_find_locked(path);

  if (entry != NULL && offset <= SIZE_MAX - length)
  {
    size_t end = (size_t)offset + length;

    if (end > entry->size)
    {
      smb_hidden_resize_locked(entry, end);
    }

    if (offset < entry->capacity)
    {
      size_t room = entry->capacity - (size_t)offset;
      memcpy(entry->data + offset, data, length < room ? length : room);
    }
  }

  xSemaphoreGive(s_mutex);
}

size_t smb_hidden_read(const char *path, uint64_t offset, void *data, size_t length)
{
  size_t count = 0;

  if (!smb_hidden_lock())
  {
    return 0;
  }

  smb_hidden_entry_t *entry = smb_hidden_find_locked(path);

  if (entry != NULL && offset < entry->size)
  {
    count = entry->size - (size_t)offset;
    count = count < length ? count : length;
    memset(data, 0, count);

    if (offset < entry->capacity)
    {
      size_t kept = entry->capacity - (size_t)offset;
      memcpy(data, entry->data + offset, count < kept ? count : kept);
    }
  }

  xSemaphoreGive(s_mutex);
  return count;
}
