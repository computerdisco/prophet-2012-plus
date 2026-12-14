#ifndef __AUDIOFILEH__
#define __AUDIOFILEH__

#include <wx/wx.h>
#include <vector>
#include <stdint.h>

// A forgiving WAV reader for the importers: PCM 8/16/24/32-bit, 32/64-bit float, WAVE_FORMAT_EXTENSIBLE, any number of channels
// (mixed to mono), odd chunks and padding skipped. The result is 12-bit offset-binary words (2048 = silence), as the Prophet code uses.
namespace AudioFile
{
   bool isAiff(const wxString &path);                                   // by the file name: .aif .aiff .aifc
   // AIFF/AIFC (big-endian PCM 8/16/24/32-bit, float, "sowt" little-endian) is turned into a plain 16-bit WAV in a temporary folder, for the
   // importers that read WAV files directly. Returns the path of that WAV, or an empty string (and the reason).
   wxString toTempWav(const wxString &aiffPath, wxString &why);
   bool read(const wxString &path, std::vector<uint16_t> &words12, unsigned &sampleRate, wxString &why);
   // WAV only, as floats (-1..1), for callers that do their own conversion. channel: -1 mixes all channels, 0 = left, 1 = right
   // (a mono file answers with its one channel either way).
   bool readWavFloat(const wxString &path, int channel, std::vector<float> &out, unsigned &sampleRate, wxString &why);
}

#endif
