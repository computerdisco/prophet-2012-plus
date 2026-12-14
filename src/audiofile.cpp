#include "types.h"
#include <wx/wx.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <algorithm>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include "audiofile.h"

namespace AudioFile
{
   static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
   static uint32_t rd32(const uint8_t *p) { return (uint32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24)); }


   static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
   static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }

   bool isAiff(const wxString &path)
   {
      wxString l = path.Lower();
      return l.EndsWith(wxT(".aif")) || l.EndsWith(wxT(".aiff")) || l.EndsWith(wxT(".aifc"));
   }

   // decodes AIFF / AIFC into interleaved floats (-1..1)
   static bool decodeAiff(const std::vector<uint8_t> &b, std::vector<float> &out, unsigned &ch, unsigned &rate, wxString &why)
   {
      if(b.size() < 30 || memcmp(&b[0], "FORM", 4) != 0 || (memcmp(&b[8], "AIFF", 4) != 0 && memcmp(&b[8], "AIFC", 4) != 0)) { why = wxT("it is not an AIFF file"); return false; }
      const bool aifc = memcmp(&b[8], "AIFC", 4) == 0;
      unsigned bits = 0; uint32_t frames = 0; char comp[5] = "NONE"; bool haveComm = false;
      size_t pos = 12, dataPos = 0, dataLen = 0;
      while(pos + 8 <= b.size())
      {
         uint32_t sz = be32(&b[pos + 4]); size_t body = pos + 8;
         if(!memcmp(&b[pos], "COMM", 4) && body + 18 <= b.size())
         {
            ch = be16(&b[body]); frames = be32(&b[body + 2]); bits = be16(&b[body + 6]);
            // 80-bit IEEE extended sample rate
            int e = ((b[body + 8] & 0x7f) << 8) | b[body + 9];
            uint64_t m = 0; for(int i = 0; i < 8; i++) m = (m << 8) | b[body + 10 + i];
            double r = e == 0 && m == 0 ? 0.0 : ldexp((double)m, e - 16383 - 63);
            rate = (r >= 0 && r < 1000000.0) ? (unsigned)(r + 0.5) : 0;                    // a damaged header can give inf; 0 is refused below
            if(aifc && sz >= 22 && body + 22 <= b.size()) { memcpy(comp, &b[body + 18], 4); comp[4] = 0; }
            haveComm = true;
         }
         else if(!memcmp(&b[pos], "SSND", 4) && body + 8 <= b.size())
         {
            size_t off = be32(&b[body]);
            dataPos = body + 8 + off;
            dataLen = (sz >= 8 + off) ? sz - 8 - off : 0;
            if(dataPos > b.size()) dataLen = 0; else if(dataPos + dataLen > b.size()) dataLen = b.size() - dataPos;
         }
         pos = body + sz + (sz & 1);
      }
      if(!haveComm) { why = wxT("it has no COMM chunk"); return false; }
      if(!dataPos || !dataLen) { why = wxT("it has no audio data"); return false; }
      if(ch < 1 || rate < 1000 || rate > 400000) { why = wxString::Format(wxT("odd format (%d channels, %u Hz)"), (int)ch, rate); return false; }
      const bool le = !strcmp(comp, "sowt");
      const bool flt = !strcmp(comp, "fl32") || !strcmp(comp, "FL32") || !strcmp(comp, "fl64") || !strcmp(comp, "FL64");
      if(!(!strcmp(comp, "NONE") || !strcmp(comp, "none") || le || flt)) { why = wxString::Format(wxT("it is compressed audio (%s); save it as plain AIFF or WAV"), wxString::FromUTF8(comp)); return false; }
      if(flt ? !(bits == 32 || bits == 64) : !(bits == 8 || bits == 16 || bits == 24 || bits == 32)) { why = wxString::Format(wxT("%d-bit audio is not supported"), (int)bits); return false; }
      const size_t bytesPer = bits / 8, frame = bytesPer * ch;
      size_t n = std::min<size_t>(dataLen / frame, frames ? frames : dataLen / frame);
      if(n < 2) { why = wxT("it holds almost no audio"); return false; }
      n = std::min<size_t>(n, 8u * 1000 * 1000);
      out.resize(n * ch);
      for(size_t i = 0; i < n * ch; i++)
      {
         const uint8_t *p = &b[dataPos + i * bytesPer]; double x = 0;
         if(flt) { if(bits == 32) { uint32_t u = be32(p); float v; memcpy(&v, &u, 4); x = v; } else { uint64_t u = 0; for(int k = 0; k < 8; k++) u = (u << 8) | p[k]; double v; memcpy(&v, &u, 8); x = v; } }
         else if(bits == 8) x = (int8_t)p[0] / 128.0;
         else if(bits == 16) { int16_t v = le ? (int16_t)rd16(p) : (int16_t)be16(p); x = v / 32768.0; }
         else if(bits == 24) { int32_t v = le ? (int32_t)((p[0] << 8) | (p[1] << 16) | ((uint32_t)p[2] << 24)) : (int32_t)((p[2] << 8) | (p[1] << 16) | ((uint32_t)p[0] << 24)); x = (v >> 8) / 8388608.0; }
         else { int32_t v = le ? (int32_t)rd32(p) : (int32_t)be32(p); x = v / 2147483648.0; }
         if(x != x) x = 0;
         out[i] = (float)std::max(-1.0, std::min(1.0, x));
      }
      return true;
   }

   static bool slurp(const wxString &path, std::vector<uint8_t> &b, wxString &why)
   {
      FILE *f = fopen(path.mb_str(), "rb");
      if(!f) { why = wxT("the file cannot be opened"); return false; }
      fseek(f, 0, SEEK_END); long total = ftell(f); fseek(f, 0, SEEK_SET);
      b.resize((size_t)std::max(0L, total));
      size_t got = total > 0 ? fread(&b[0], 1, (size_t)total, f) : 0; fclose(f);
      b.resize(got);
      return true;
   }

   wxString toTempWav(const wxString &aiffPath, wxString &why)
   {
      std::vector<uint8_t> b; std::vector<float> d; unsigned ch = 0, rate = 0;
      if(!slurp(aiffPath, b, why) || !decodeAiff(b, d, ch, rate, why)) return wxEmptyString;
      wxString dir = wxStandardPaths::Get().GetTempDir() + wxT("/p2k-aiff");
      wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
      wxString out = dir + wxT("/") + wxFileName(aiffPath).GetName() + wxT(".wav");
      FILE *f = fopen(out.mb_str(), "wb");
      if(!f) { why = wxT("cannot write a temporary copy"); return wxEmptyString; }
      uint32_t dataBytes = (uint32_t)(d.size() * 2);
      auto w32 = [&](uint32_t v) { uint8_t t[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) }; fwrite(t, 1, 4, f); };
      auto w16 = [&](uint16_t v) { uint8_t t[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; fwrite(t, 1, 2, f); };
      fwrite("RIFF", 1, 4, f); w32(36 + dataBytes); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16((uint16_t)ch); w32(rate); w32(rate * ch * 2); w16((uint16_t)(ch * 2)); w16(16);
      fwrite("data", 1, 4, f); w32(dataBytes);
      for(float v : d) w16((uint16_t)(int16_t)floorf((v != v ? 0.0f : std::max(-1.0f, std::min(1.0f, v))) * 32767.0f + 0.5f));
      fclose(f);
      return out;
   }

   bool readWavFloat(const wxString &path, int channel, std::vector<float> &out, unsigned &sampleRate, wxString &why)
   {
      out.clear();
      FILE *f = fopen(path.mb_str(), "rb");
      if(!f) { why = wxT("the file cannot be opened"); return false; }
      fseek(f, 0, SEEK_END); long total = ftell(f); fseek(f, 0, SEEK_SET);
      if(total < 44) { fclose(f); why = wxT("the file is too short to be a WAV"); return false; }
      if(total > 512L * 1024 * 1024) { fclose(f); why = wxT("the file is too large"); return false; }
      std::vector<uint8_t> b((size_t)total);
      size_t got = fread(&b[0], 1, (size_t)total, f); fclose(f);
      if(got < (size_t)total) b.resize(got);
      if(b.size() < 44 || (memcmp(&b[0], "RIFF", 4) != 0 && memcmp(&b[0], "RF64", 4) != 0) || memcmp(&b[8], "WAVE", 4) != 0) { why = wxT("it is not a RIFF/WAVE file"); return false; }

      uint16_t tag = 0, ch = 0, bits = 0; uint32_t rate = 0; bool haveFmt = false;
      size_t pos = 12, dataPos = 0, dataLen = 0;
      while(pos + 8 <= b.size())
      {
         uint32_t sz = rd32(&b[pos + 4]); size_t body = pos + 8;
         if(!memcmp(&b[pos], "fmt ", 4) && body + 16 <= b.size())
         {
            tag = rd16(&b[body]); ch = rd16(&b[body + 2]); rate = rd32(&b[body + 4]); bits = rd16(&b[body + 14]);
            if(tag == 0xFFFE && sz >= 26 && body + 26 <= b.size()) tag = rd16(&b[body + 24]);        // extensible: the real format is in the sub-format
            haveFmt = true;
         }
         else if(!memcmp(&b[pos], "data", 4))
         {
            dataPos = body;
            dataLen = (sz == 0 || sz == 0xFFFFFFFFu || body + sz > b.size()) ? b.size() - body : sz;   // streamed / unfinished files too
            break;
         }
         pos = body + sz + (sz & 1);
      }
      if(!haveFmt) { why = wxT("it has no format chunk"); return false; }
      if(!dataPos || !dataLen) { why = wxT("it has no audio data"); return false; }
      if(ch < 1 || rate < 1000 || rate > 400000) { why = wxString::Format(wxT("odd format (%d channels, %u Hz)"), (int)ch, rate); return false; }
      const bool isFloat = tag == 3;
      if(!(tag == 1 || tag == 3)) { why = wxString::Format(wxT("it is compressed audio (format %d); save it as plain PCM WAV"), (int)tag); return false; }
      if(!((!isFloat && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (isFloat && (bits == 32 || bits == 64)))) { why = wxString::Format(wxT("%d-bit %s is not supported"), (int)bits, isFloat ? wxT("float") : wxT("PCM")); return false; }
      const size_t bytesPer = bits / 8, frame = bytesPer * ch;
      size_t frames = dataLen / frame;
      if(frames < 2) { why = wxT("it holds almost no audio"); return false; }
      frames = std::min<size_t>(frames, 8u * 1000 * 1000);
      out.resize(frames);
      const uint8_t *d = &b[dataPos];
      for(size_t i = 0; i < frames; i++)
      {
         double acc = 0;
         const unsigned first = channel < 0 ? 0 : std::min<unsigned>((unsigned)channel, ch - 1), count = channel < 0 ? ch : 1;
         for(unsigned c = first; c < first + count; c++)
         {
            const uint8_t *p = d + i * frame + c * bytesPer; double x = 0;
            if(isFloat) { if(bits == 32) { float v; memcpy(&v, p, 4); x = v; } else { double v; memcpy(&v, p, 8); x = v; } }
            else if(bits == 8) x = ((int)p[0] - 128) / 128.0;
            else if(bits == 16) x = (int16_t)rd16(p) / 32768.0;
            else if(bits == 24) { int32_t v = (int32_t)((p[0] << 8) | (p[1] << 16) | ((uint32_t)p[2] << 24)); x = (v >> 8) / 8388608.0; }
            else { int32_t v = (int32_t)rd32(p); x = v / 2147483648.0; }
            acc += x;
         }
         double m = acc / count;
         if(m != m) m = 0;
         m = std::max(-1.0, std::min(1.0, m));
         out[i] = (float)m;
      }
      sampleRate = rate;
      return true;
   }

   bool read(const wxString &path, std::vector<uint16_t> &words12, unsigned &sampleRate, wxString &why)
   {
      words12.clear();
      if(isAiff(path))
      {
         std::vector<uint8_t> b; std::vector<float> d; unsigned ch = 0, r = 0;
         if(!slurp(path, b, why) || !decodeAiff(b, d, ch, r, why)) return false;
         size_t frames = d.size() / ch; words12.resize(frames);
         for(size_t i = 0; i < frames; i++)
         {
            double m = 0; for(unsigned c = 0; c < ch; c++) m += d[i * ch + c];
            m /= ch;
            words12[i] = (uint16_t)std::max(0, std::min(4095, 2048 + (int)floor(m * 2047.0 + 0.5)));
         }
         sampleRate = r;
         return true;
      }
      std::vector<float> v;
      if(!readWavFloat(path, -1, v, sampleRate, why)) return false;
      words12.resize(v.size());
      for(size_t i = 0; i < v.size(); i++) words12[i] = (uint16_t)std::max(0, std::min(4095, 2048 + (int)floor(v[i] * 2047.0 + 0.5)));
      return true;
   }
}
