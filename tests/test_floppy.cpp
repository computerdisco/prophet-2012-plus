// Standalone test: decode every .hfe given, check CRCs, re-encode and decode again.
#include "../src/floppyimage.h"
#include <stdio.h>
int main(int argc, char **argv)
{
   int total = 0, failed = 0, badtotal = 0, roundtrip_fail = 0;
   for(int i = 1; i < argc; i++)
   {
      std::vector<uint8_t> img, img2, hfe;
      int sides = 0, bad = 0, sides2 = 0, bad2 = 0;
      std::string err;
      total++;
      if(!Floppy::readImage(argv[i], img, sides, bad, err)) { printf("FAIL %s: %s\n", argv[i], err.c_str()); failed++; continue; }
      badtotal += bad;
      if(bad) printf("bad sectors %d: %s\n", bad, argv[i]);
      if(!Floppy::rawToHfe(img, sides, hfe, err)) { printf("ENC FAIL %s: %s\n", argv[i], err.c_str()); roundtrip_fail++; continue; }
      if(!Floppy::hfeToRaw(hfe, img2, sides2, bad2, err) || bad2 || sides2 != sides || img2 != img) { printf("ROUNDTRIP MISMATCH %s (bad2=%d)\n", argv[i], bad2); roundtrip_fail++; }
      if(i == 1) { FILE *f = fopen("/tmp/rt_test.hfe", "wb"); fwrite(hfe.data(), 1, hfe.size(), f); fclose(f); f = fopen("/tmp/rt_test.img", "wb"); fwrite(img.data(), 1, img.size(), f); fclose(f); }
   }
   printf("%d images, %d unreadable, %d bad sectors total, %d round-trip failures\n", total, failed, badtotal, roundtrip_fail);
   return 0;
}
