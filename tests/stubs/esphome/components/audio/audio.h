// PC stand-in for ESPHome's audio file type (tests only)
#pragma once
#include <cstddef>
#include <cstdint>
namespace esphome { namespace audio {
enum class AudioFileType : uint8_t { NONE = 0, WAV, MP3, FLAC };
struct AudioFile { const uint8_t *data; size_t length; AudioFileType file_type; };
} }
