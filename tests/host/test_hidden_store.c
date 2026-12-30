//-- Hidden files kept in RAM. Run from the repository root:
//--
//--   cc -Itests/host/stubs -Icomponents/smb_server/include -Icomponents/smb_server/src \\
//--      tests/host/test_hidden_store.c -o /tmp/ths && /tmp/ths

#include <assert.h>
#include <stdio.h>

#include "smb_hidden.c"

int main(void)
{
  bool directory = true;
  size_t size = 9;
  char text[16] = "";

  assert(!smb_hidden_find("/rfs/._a", &directory, &size));
  smb_hidden_create("/rfs/._a", false);
  smb_hidden_write("/rfs/._a", 2, "abc", 3);
  assert(smb_hidden_find("/rfs/._a", &directory, &size) && !directory && size == 5);
  assert(smb_hidden_read("/rfs/._a", 0, text, sizeof text) == 5);
  assert(memcmp(text, "\0\0abc", 5) == 0);
  smb_hidden_resize("/rfs/._a", 3);
  smb_hidden_resize("/rfs/._a", 5);
  assert(smb_hidden_read("/rfs/._a", 2, text, sizeof text) == 3 && text[0] == 'a' && text[1] == 0);

  //-- Past the limit only the size is kept.
  smb_hidden_write("/rfs/._a", SMB_HIDDEN_FILE_MAX + 10u, "z", 1);
  assert(smb_hidden_find("/rfs/._a", &directory, &size) && size == SMB_HIDDEN_FILE_MAX + 11u);

  smb_hidden_remove("/rfs/._a");
  assert(!smb_hidden_find("/rfs/._a", &directory, &size));

  //-- The least recently used one makes room.
  for (int number = 0; number <= SMB_HIDDEN_COUNT; number++)
  {
    char path[32];
    snprintf(path, sizeof path, "/rfs/.%d", number);
    smb_hidden_create(path, false);
    assert(smb_hidden_find("/rfs/.0", &directory, &size));
  }

  assert(!smb_hidden_find("/rfs/.1", &directory, &size));
  puts("hidden store tests passed");
  return 0;
}
