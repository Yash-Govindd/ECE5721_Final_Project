
/* current authentication regression tests run on a PC with EEPROM mocks.
   gcc -std=c99 -Wall -Wextra -I. -Itests/mocks \
       test_auth.c auth.c eeprom_storage.c security_commands.c -o test_auth
   ./test_auth

*/
#include "tests/test_security_host.c"
