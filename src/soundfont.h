#ifndef __SOUNDFONTH__
#define __SOUNDFONTH__

#include <list>
class SoundFontSample;

class SoundFont
{
public:
   bool load(const char *filename);

   const std::list<SoundFontSample>& getSampleList(void) const { return m_samples; };

private:
   std::list<SoundFontSample> m_samples;
};


#endif
