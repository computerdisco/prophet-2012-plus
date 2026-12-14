#include "floppyimage.h"
#include <stdio.h>
#include <string.h>

namespace Floppy
{

static const uint16_t SYNC_A1 = 0x4489;   // 0xA1 with missing clock bit
static const int HFE_TRACK_BYTES = 12500;  // cell bytes per side and track (DD, 300rpm, 250kbit/s)

static uint16_t crc16(const uint8_t *d, size_t len, uint16_t crc = 0xFFFF)
{
   for(size_t i = 0; i < len; i++)
   {
      crc ^= (uint16_t)d[i] << 8;
      for(int k = 0; k < 8; k++)
         crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
   }
   return crc;
}

// ---------------------------------------------------------------------------------------------
// MFM decode
// ---------------------------------------------------------------------------------------------

// HFE stores the cell stream LSB first.
static inline int cellAt(const std::vector<uint8_t> &t, size_t i) { return (t[i >> 3] >> (i & 7)) & 1; }

static uint8_t decodeByte(const std::vector<uint8_t> &t, size_t cell)
{
   uint8_t v = 0;
   for(int k = 0; k < 8; k++)
      v = (uint8_t)((v << 1) | cellAt(t, cell + 1 + 2 * k));
   return v;
}

struct FoundSector { int c, h, r, n; std::vector<uint8_t> data; bool ok; };

static void decodeTrack(const std::vector<uint8_t> &t, std::vector<FoundSector> &out)
{
   size_t ncells = t.size() * 8;
   std::vector<size_t> syncs;
   uint32_t w = 0;
   for(size_t i = 0; i < ncells; i++)
   {
      w = ((w << 1) | cellAt(t, i)) & 0xFFFF;
      if(i >= 15 && w == SYNC_A1)
         syncs.push_back(i - 15);
   }
   // collect marks: three consecutive syncs followed by an address mark byte
   for(size_t s = 0; s + 2 < syncs.size(); s++)
   {
      if(syncs[s + 1] != syncs[s] + 16 || syncs[s + 2] != syncs[s] + 32)
         continue;
      size_t p = syncs[s] + 48;
      if(p + 16 * 7 >= ncells) continue;
      if(decodeByte(t, p) != 0xFE) continue;
      uint8_t hdr[4];
      for(int i = 0; i < 4; i++) hdr[i] = decodeByte(t, p + 16 * (1 + i));
      uint16_t idcrc = (uint16_t)((decodeByte(t, p + 16 * 5) << 8) | decodeByte(t, p + 16 * 6));
      uint8_t idbuf[8] = { 0xA1, 0xA1, 0xA1, 0xFE, hdr[0], hdr[1], hdr[2], hdr[3] };
      if(crc16(idbuf, 8) != idcrc) continue;
      FoundSector fs; fs.c = hdr[0]; fs.h = hdr[1]; fs.r = hdr[2]; fs.n = hdr[3]; fs.ok = false;
      size_t size = (size_t)128 << (fs.n & 7);
      // data address mark must follow within 60 bytes
      for(size_t q = s + 3; q + 2 < syncs.size() && syncs[q] < p + 16 * 70; q++)
      {
         if(syncs[q + 1] != syncs[q] + 16 || syncs[q + 2] != syncs[q] + 32) continue;
         size_t d = syncs[q] + 48;
         uint8_t mark = decodeByte(t, d);
         if(mark != 0xFB && mark != 0xF8) continue;
         if(d + 16 * (1 + size + 2) > ncells) break;
         std::vector<uint8_t> buf(4 + size);
         buf[0] = buf[1] = buf[2] = 0xA1; buf[3] = mark;
         for(size_t i = 0; i < size; i++) buf[4 + i] = decodeByte(t, d + 16 * (1 + i));
         uint16_t dcrc = (uint16_t)((decodeByte(t, d + 16 * (1 + size)) << 8) | decodeByte(t, d + 16 * (2 + size)));
         fs.ok = (crc16(buf.data(), buf.size()) == dcrc);
         fs.data.assign(buf.begin() + 4, buf.end());
         break;
      }
      out.push_back(fs);
   }
}

bool hfeToRaw(const std::vector<uint8_t> &d, std::vector<uint8_t> &img, int &sides, int &bad, std::string &err)
{
   bad = 0;
   if(d.size() < 1024 || memcmp(d.data(), "HXCPICFE", 8) != 0)
   {
      err = "not an HFE v1 image";
      return false;
   }
   int ntracks = d[9];
   int nsides = d[10];
   size_t lut = ((size_t)d[18] | ((size_t)d[19] << 8)) * 512;
   if(ntracks != TRACKS || (nsides != 1 && nsides != 2) || d[11] != 0)
   {
      err = "unsupported HFE geometry/encoding (need 80 tracks, 1-2 sides, ISO/IBM MFM)";
      return false;
   }
   sides = nsides;
   img.assign(imageSize(sides), 0);
   for(int t = 0; t < ntracks; t++)
   {
      if(lut + 4 * t + 4 > d.size()) { err = "truncated HFE"; return false; }
      size_t off = ((size_t)d[lut + 4 * t] | ((size_t)d[lut + 4 * t + 1] << 8)) * 512;
      size_t len = (size_t)d[lut + 4 * t + 2] | ((size_t)d[lut + 4 * t + 3] << 8);
      if(off + len > d.size()) { err = "truncated HFE track data"; return false; }
      std::vector<uint8_t> side[2];
      for(size_t i = 0; i < len; i += 512)
      {
         size_t n = (len - i < 512) ? len - i : 512;
         side[0].insert(side[0].end(), d.begin() + off + i, d.begin() + off + i + (n < 256 ? n : 256));
         if(n > 256)
            side[1].insert(side[1].end(), d.begin() + off + i + 256, d.begin() + off + i + n);
      }
      for(int s = 0; s < sides; s++)
      {
         std::vector<FoundSector> secs;
         decodeTrack(side[s], secs);
         bool got[6] = { false, false, false, false, false, false };
         for(size_t k = 0; k < secs.size(); k++)
         {
            const FoundSector &f = secs[k];
            if(f.r < 0 || f.r > 5 || got[f.r]) continue;
            size_t want = f.r < 5 ? SEC_LARGE : SEC_SMALL;
            if(f.data.size() != want) continue;
            if(!f.ok) continue;
            memcpy(&img[secOffset(t, s, sides, f.r)], f.data.data(), want);
            got[f.r] = true;
         }
         for(int r = 0; r < 6; r++) if(!got[r]) bad++;
      }
   }
   return true;
}

// ---------------------------------------------------------------------------------------------
// MFM encode
// ---------------------------------------------------------------------------------------------

class CellWriter
{
public:
   CellWriter(size_t bytes) : m_cells(bytes, 0), m_pos(0), m_prev(0) {}
   // data byte -> 16 cells, MFM rule: clock bit = 1 only between two 0 data bits
   void dataByte(uint8_t b)
   {
      for(int k = 7; k >= 0; k--)
      {
         int bit = (b >> k) & 1;
         put(!m_prev && !bit ? 1 : 0);
         put(bit);
         m_prev = bit;
      }
   }
   void sync()   // 0xA1 with missing clock: cells 0100 0100 1000 1001
   {
      for(int k = 15; k >= 0; k--) put((SYNC_A1 >> k) & 1);
      m_prev = 1;
   }
   void bytes(const uint8_t *p, size_t n) { for(size_t i = 0; i < n; i++) dataByte(p[i]); }
   void fill(uint8_t v, size_t n) { for(size_t i = 0; i < n; i++) dataByte(v); }
   size_t pos() const { return m_pos; }
   std::vector<uint8_t> &cells() { return m_cells; }
private:
   void put(int v)
   {
      if(m_pos < m_cells.size() * 8 && v) m_cells[m_pos >> 3] |= (uint8_t)(1 << (m_pos & 7));
      m_pos++;
   }
   std::vector<uint8_t> m_cells;
   size_t m_pos;
   int m_prev;
};

static void encodeTrack(const uint8_t *secdata[6], int cyl, int head, std::vector<uint8_t> &out)
{
   CellWriter w(HFE_TRACK_BYTES);
   w.fill(0x4E, 32);
   w.fill(0x00, 12);
   for(int r = 0; r < 6; r++)
   {
      size_t size = r < 5 ? SEC_LARGE : SEC_SMALL;
      uint8_t n = r < 5 ? 3 : 1;
      w.sync(); w.sync(); w.sync();
      uint8_t idbuf[8] = { 0xA1, 0xA1, 0xA1, 0xFE, (uint8_t)cyl, (uint8_t)head, (uint8_t)r, n };
      w.dataByte(0xFE);
      for(int i = 4; i < 8; i++) w.dataByte(idbuf[i]);
      uint16_t c = crc16(idbuf, 8);
      w.dataByte((uint8_t)(c >> 8)); w.dataByte((uint8_t)c);
      w.fill(0x4E, 22);
      w.fill(0x00, 12);
      w.sync(); w.sync(); w.sync();
      w.dataByte(0xFB);
      w.bytes(secdata[r], size);
      std::vector<uint8_t> cb(4 + size);
      cb[0] = cb[1] = cb[2] = 0xA1; cb[3] = 0xFB;
      memcpy(&cb[4], secdata[r], size);
      c = crc16(cb.data(), cb.size());
      w.dataByte((uint8_t)(c >> 8)); w.dataByte((uint8_t)c);
      if(r < 5)
      {
         w.fill(0x4E, 48);
         w.fill(0x00, 12);
      }
   }
   // gap 4b: pad with 0x4E up to the end of the track
   while(w.pos() + 16 <= (size_t)HFE_TRACK_BYTES * 8)
      w.dataByte(0x4E);
   out = w.cells();
}

bool rawToHfe(const std::vector<uint8_t> &img, int sides, std::vector<uint8_t> &hfe, std::string &err)
{
   if((sides != 1 && sides != 2) || img.size() != imageSize(sides))
   {
      err = "bad raw image size";
      return false;
   }
   const size_t track_blob = ((size_t)HFE_TRACK_BYTES * 2 + 511) / 512 * 512;   // both sides interleaved, padded
   hfe.assign(512 * 2 + track_blob * TRACKS, 0);
   memcpy(&hfe[0], "HXCPICFE", 8);
   hfe[8] = 0;                 // revision
   hfe[9] = TRACKS;
   hfe[10] = (uint8_t)sides;
   hfe[11] = 0;                // ISO/IBM MFM
   hfe[12] = 250; hfe[13] = 0; // bit rate kbit/s
   hfe[14] = 0; hfe[15] = 0;   // rpm (unspecified)
   hfe[16] = 7;                // GENERIC_SHUGART_DD
   hfe[17] = 1;
   hfe[18] = 1; hfe[19] = 0;   // track LUT at block 1
   memset(&hfe[20], 0xFF, 512 - 20);
   for(int t = 0; t < TRACKS; t++)
   {
      size_t block = 2 + (track_blob / 512) * t;
      hfe[512 + 4 * t] = (uint8_t)(block & 0xFF);
      hfe[512 + 4 * t + 1] = (uint8_t)(block >> 8);
      hfe[512 + 4 * t + 2] = (uint8_t)((HFE_TRACK_BYTES * 2) & 0xFF);
      hfe[512 + 4 * t + 3] = (uint8_t)((HFE_TRACK_BYTES * 2) >> 8);
      std::vector<uint8_t> cells[2];
      for(int s = 0; s < 2; s++)
      {
         if(s < sides)
         {
            const uint8_t *sec[6];
            for(int r = 0; r < 6; r++) sec[r] = &img[secOffset(t, s, sides, r)];
            encodeTrack(sec, t, s, cells[s]);
         }
         else
            cells[s].assign(HFE_TRACK_BYTES, 0);
      }
      uint8_t *dst = &hfe[block * 512];
      for(size_t i = 0; i < (size_t)HFE_TRACK_BYTES; i += 256)
      {
         size_t n = (HFE_TRACK_BYTES - i < 256) ? HFE_TRACK_BYTES - i : 256;
         memcpy(dst, &cells[0][i], n);
         memcpy(dst + 256, &cells[1][i], n);
         dst += 512;
      }
   }
   return true;
}

// ---------------------------------------------------------------------------------------------
// file level
// ---------------------------------------------------------------------------------------------

static bool readFile(const std::string &path, std::vector<uint8_t> &data, std::string &err)
{
   FILE *f = fopen(path.c_str(), "rb");
   if(!f) { err = "cannot open " + path; return false; }
   fseek(f, 0, SEEK_END);
   long n = ftell(f);
   fseek(f, 0, SEEK_SET);
   data.resize(n > 0 ? (size_t)n : 0);
   size_t got = n > 0 ? fread(&data[0], 1, (size_t)n, f) : 0;
   fclose(f);
   if(got != data.size()) { err = "read error"; return false; }
   return true;
}

static bool hasExt(const std::string &p, const char *ext)
{
   size_t n = strlen(ext);
   if(p.size() < n) return false;
   for(size_t i = 0; i < n; i++)
   {
      char c = p[p.size() - n + i];
      if(c >= 'A' && c <= 'Z') c = (char)(c + 32);
      if(c != ext[i]) return false;
   }
   return true;
}

bool readImage(const std::string &path, std::vector<uint8_t> &img, int &sides, int &bad, std::string &err)
{
   std::vector<uint8_t> data;
   bad = 0;
   if(!readFile(path, data, err)) return false;
   if(data.size() >= 8 && memcmp(data.data(), "HXCPICFE", 8) == 0)
      return hfeToRaw(data, img, sides, bad, err);
   if(data.size() == imageSize(1)) { sides = 1; img = data; return true; }
   if(data.size() == imageSize(2)) { sides = 2; img = data; return true; }
   err = "unknown disk image type (expected .hfe, or a raw 420KB / 840KB .img)";
   return false;
}

bool writeImage(const std::string &path, const std::vector<uint8_t> &img, int sides, std::string &err)
{
   std::vector<uint8_t> out;
   if(hasExt(path, ".hfe"))
   {
      if(!rawToHfe(img, sides, out, err)) return false;
   }
   else
      out = img;
   FILE *f = fopen(path.c_str(), "wb");
   if(!f) { err = "cannot create " + path; return false; }
   size_t n = fwrite(out.data(), 1, out.size(), f);
   fclose(f);
   if(n != out.size()) { err = "write error"; return false; }
   return true;
}

}
