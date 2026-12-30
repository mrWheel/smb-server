//-- Which resolved paths are never stored. Run from the repository root:
//--
//--   cc -Itests/host/stubs -Icomponents/smb_server/include -Icomponents/smb_server/src \\
//--      tests/host/test_hidden_path.c -o /tmp/thp && /tmp/thp

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "smb_path.c"

int main(void)
{
  assert(smb_path_is_hidden("/rfs", "/rfs/.DS_Store"));
  assert(smb_path_is_hidden("/rfs", "/rfs/._hours.csv"));
  assert(smb_path_is_hidden("/rfs", "/rfs/.Trashes/501/file"));
  assert(smb_path_is_hidden("/rfs", "/rfs/dir/.hidden"));
  assert(!smb_path_is_hidden("/rfs", "/rfs/hours.rfs"));
  assert(!smb_path_is_hidden("/rfs", "/rfs/a.b/c."));
  assert(!smb_path_is_hidden("/rfs", "/rfs"));
  assert(!smb_path_is_hidden("/mnt/.data", "/mnt/.data/file"));
  puts("hidden path tests passed");
  return 0;
}
