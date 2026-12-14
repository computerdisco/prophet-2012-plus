#include "../src/disk440.h"
#include <stdio.h>
int main(int argc, char **argv)
{
   Disk440::Disk d; std::string err;
   if(!Disk440::load(argv[1], d, err)) { printf("ERR %s\n", err.c_str()); return 1; }
   printf("disk '%s' rev %d type %s sides %d bad %d\n", d.name.c_str(), d.rev, Disk440::typeName(d.type).c_str(), d.sides, d.badSectors);
   for(auto &s : d.sound) if(s.present) { printf("%2d %-8s %6zu words %5d Hz root %d  begin %u finish %u  A %u..%u\n", s.slot, s.name.c_str(), s.words.size(), s.hz, s.rootKey, s.begin, s.finish, s.a.start, s.a.end); if(argc > 2 && s.slot == atoi(argv[2])) for(int k = 0; k < 2; k++) { printf(" set %c\n", 'A' + k); for(auto &l : Disk440::describe(s, k)) printf("   %s\n", l.c_str()); } }
   return 0;
}
