#include "types.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <vector>
#include "audiofile.h"
#include "wave.h"
#include "logger.h"
#ifndef _CONSOLE
   #include <wx/wx.h>
#endif
#include "stopwatch.h"
#include "proph2000.h"



//#define LOG_LOAD_WAVE_PARAM


Wave::Wave(Logger *log) : 
   m_sample_data(NULL), m_words(0), m_sample_rate(0), m_sample_resource(NULL), m_sample_resource_size(0),
   m_loop_enabled(false), m_loop_end(0), m_loop_type(LOOP_UNDEF), m_wave_resource_length(0), m_log(log)
{
}


Wave::Wave(uint16_t *sampledata, uint32_t words, uint32_t samplerate) : 
   m_sample_rate(samplerate), m_loop_start(0), m_loop_end(0), m_loop_type(LOOP_UNDEF), m_loop_enabled(false), m_wave_resource_length(0)
{
   uint32_t i;
   m_sample_data = new(uint16_t[words]);
   for(i = 0; i < words; i++)
   {
      int32_t val;
      val = sampledata[i] - (4096 / 2);
      m_sample_data[i] = ((uint16_t)val << 4);
   }
   m_words = words;

   m_sample_resource_size = (words * 2) + 1000;
   m_sample_resource = new(uint8_t[m_sample_resource_size]);
   
   updateWaveResource();
}


Wave::~Wave()
{
   if(m_sample_data)
   {
      delete[] m_sample_data;
   }
   if(m_sample_resource)
   {
      delete[] m_sample_resource;
   }
}


bool Wave::save(const char *filename) const
{
   bool retval = false;
   FILE *myF;
   myF = fopen(filename, "wb");
   if(myF)
   {
      fwrite(m_sample_resource, 1, m_wave_resource_length, myF);

      fclose(myF);
      retval = true;
   }
   return retval;
}


// The samples are decoded by AudioFile (which checks every size in the file); here they become 12-bit words, and any loop
// stored in a "smpl" chunk is picked up. A damaged or unsupported file returns false and leaves the object empty.
bool Wave::load(const char *filename, channel_mode_te channel_mode)
{
   delete[] m_sample_data;       m_sample_data = NULL;
   delete[] m_sample_resource;   m_sample_resource = NULL;
   m_words = 0; m_sample_rate = 0; m_wave_resource_length = 0; m_sample_resource_size = 0;
   m_loop_start = 0; m_loop_end = 0; m_loop_type = LOOP_UNDEF; m_loop_enabled = false;

   std::vector<float> v; unsigned rate = 0; wxString why;
   const int channel = channel_mode == WAVE_LEFT ? 0 : channel_mode == WAVE_RIGHT ? 1 : -1;
   if(!AudioFile::readWavFloat(wxString(filename, wxConvLibc), channel, v, rate, why))
   {
      if(m_log) m_log->log("Wave::load(%s) failed: %s", filename, (const char *)why.utf8_str());
      return false;
   }

   m_words = (uint32_t)v.size();
   if(m_words > WAVE_LOAD_MAX_WORDS * 2) m_words = WAVE_LOAD_MAX_WORDS * 2;
   m_sample_rate = rate;
   m_loop_end = m_words;
   m_sample_data = new uint16_t[m_words + 4096]();
   for(uint32_t i = 0; i < m_words; i++)
   {
      int w = 2048 + (int)floorf(v[i] * 2048.0f);        // the top 12 bits, so exported Prophet samples come back unchanged
      m_sample_data[i] = (uint16_t)(w < 0 ? 0 : w > 4095 ? 4095 : w);
   }

   FILE *f = fopen(filename, "rb");
   if(f)
   {
      processLoopInfo(f);
      fclose(f);
   }

   m_sample_resource_size = (m_words * 2) + 1000;
   m_sample_resource = new uint8_t[m_sample_resource_size];
   updateWaveResource();
   return true;
}

void Wave::processLoopInfo(FILE *file)
{
   fseek(file, 0, SEEK_END); const long total = ftell(file);
   long pos = 12;                                       // past "RIFF", size, "WAVE"
   uint8_t h[8];
   while(pos + 8 <= total && fseek(file, pos, SEEK_SET) == 0 && fread(h, 1, 8, file) == 8)
   {
      const uint32_t size = (uint32_t)h[4] | ((uint32_t)h[5] << 8) | ((uint32_t)h[6] << 16) | ((uint32_t)h[7] << 24);
      if(memcmp(h, "smpl", 4) == 0)
      {
         uint8_t b[52];                                  // 36 bytes of header, then the first loop
         if(size < 52 || fread(b, 1, sizeof b, file) != sizeof b) return;
         auto u32 = [&](int at) { return (uint32_t)b[at] | ((uint32_t)b[at + 1] << 8) | ((uint32_t)b[at + 2] << 16) | ((uint32_t)b[at + 3] << 24); };
         if(u32(28) == 0) return;                        // no loops listed
         const uint32_t type = u32(40), start = u32(44), end = u32(48);
         if(start > end || start >= m_words) return;
         m_loop_type = type == 0 ? LOOP_NORMAL : type == 1 ? LOOP_BF : type == 2 ? LOOP_REVERSE : LOOP_UNDEF;
         m_loop_start = start;
         m_loop_end = end > m_words ? m_words : end;
         m_loop_enabled = true;
         return;
      }
      if((long)size > total - pos - 8) return;
      pos += 8 + (long)size + (size & 1);
   }
}

void Wave::updateWaveResource(void)
{
   uint32_t i;
   uint32_t t_u32;
   uint16_t t_u16;
   uint32_t *p32;
   uint16_t *p16;

   if(!m_sample_resource)
   {
      m_sample_resource = new(uint8_t[(1000 * 2) + 1000 + (m_words * 2)]);
   }

   m_sample_resource[0] = 'R';
   m_sample_resource[1] = 'I';
   m_sample_resource[2] = 'F';
   m_sample_resource[3] = 'F';

   t_u32 = 36 + m_words;
   p32 = (uint32_t*)&m_sample_resource[4];
   *p32 = t_u32;

   m_sample_resource[8] = 'W';
   m_sample_resource[9] = 'A';
   m_sample_resource[10] = 'V';
   m_sample_resource[11] = 'E';
      
   m_sample_resource[12] = 'f';
   m_sample_resource[13] = 'm';
   m_sample_resource[14] = 't';
   m_sample_resource[15] = ' ';

   t_u32 = 16;
   p32 = (uint32_t*)&m_sample_resource[16];
   *p32 = t_u32;
     
   t_u16 = 1;  // audio format = pcm
   p16 = (uint16_t*)&m_sample_resource[20];
   *p16 = t_u16;

   t_u16 = 1;  // num channels
   p16 = (uint16_t*)&m_sample_resource[22];
   *p16 = t_u16;

   t_u32 = m_sample_rate; // sample rate
   p32 = (uint32_t*)&m_sample_resource[24];
   *p32 = t_u32;

   t_u32 = m_sample_rate * 1 * 2; // == SampleRate * NumChannels * BitsPerSample/8
   p32 = (uint32_t*)&m_sample_resource[28];
   *p32 = t_u32;
   
   t_u16 = 2;  // block align
   p16 = (uint16_t*)&m_sample_resource[32];
   *p16 = t_u16;

   t_u16 = 16;  // 16 bit
   p16 = (uint16_t*)&m_sample_resource[34];
   *p16 = t_u16;

   m_sample_resource[36] = 'd';
   m_sample_resource[37] = 'a';
   m_sample_resource[38] = 't';
   m_sample_resource[39] = 'a';


   t_u32 = m_words * 2; // == NumSamples * NumChannels * BitsPerSample/8
   p32 = (uint32_t*)&m_sample_resource[40];
   *p32 = t_u32;

   for(i = 0; i < m_words; i++)
   {
      m_sample_resource[(i * 2) + 44 + 1] = (m_sample_data[i] & 0xff00) >> 8;
      m_sample_resource[(i * 2) + 44] = m_sample_data[i] & 0xff;
   }

   m_wave_resource_length = (m_words * 2) + 44;

   if(m_loop_type != LOOP_UNDEF)
   {
      m_sample_resource[m_wave_resource_length++] = 's';
      m_sample_resource[m_wave_resource_length++] = 'm';
      m_sample_resource[m_wave_resource_length++] = 'p';
      m_sample_resource[m_wave_resource_length++] = 'l';

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 36 + (1 * 24) ; // chunk size (36 + (Num Sample Loops * 24) )

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // Manufacturer

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // Product

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // Sample Period

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // MIDI Unity Note

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // MIDI Pitch Fraction

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // SMPTE Format

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // SMPTE Offset

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 1; // Num Sample Loops

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0; // Sampler Data

      // loop 1
      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 1; // Cue Point ID

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      switch(m_loop_type)
      {
         case LOOP_NORMAL:
            *p32 = 0; // Type
            break;
         case LOOP_REVERSE:
            *p32 = 2; // Type
            break;
         case LOOP_BF:
            *p32 = 1; // Type
            break;
         case LOOP_UNDEF:
            *p32 = 0; // Type
            break;
         default:
            break;
      }

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = m_loop_start; 

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = m_loop_end; 

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0;  // Fraction

      p32 = (uint32_t*)&m_sample_resource[m_wave_resource_length];
      m_wave_resource_length += 4;
      *p32 = 0;  // Play Count
   }

   // the RIFF size is everything after its own eight bytes: it was words + 36, which is short by the second byte of every sample (and the loop chunk)
   *(uint32_t*)&m_sample_resource[4] = (uint32_t)(m_wave_resource_length - 8);
}


void Wave::setLoopStart(uint32_t words)
{ 
   m_loop_start = words; 
   updateWaveResource();
}

void Wave::setLoopEnd(uint32_t words)
{ 
   m_loop_end = words; 
   updateWaveResource();
}


void Wave::setLoopType(loop_mode_te type) 
{ 
   m_loop_type = type; 
   updateWaveResource();
}




