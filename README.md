# SPIC - Sound Picture Encoder/Decoder

![SPIC Logo](https://img.shields.io/badge/SPIC-Audio%20Image%20Codec-blue)
![License](https://img.shields.io/badge/License-MIT-green)
![Platform](https://img.shields.io/badge/Platform-Linux-lightgrey)
![C](https://img.shields.io/badge/Language-C-orange)

**SPIC** (Sound Picture Encoder/Decoder) is a cool system for encoding images into audio tones and decoding them back with 100% data integrity. Think of it as "fax over audio" or "image sonification" with perfect reconstruction.

## 🎯 Features

- **Multi-Format Support**: PNG, JPEG, GIF, BMP, TIFF (anything ImageMagick supports)
- **Color Space Detection**: Automatically detects RGB, RGBA, and Grayscale images
- **Data Integrity**: CRC-32 verification ensures perfect reconstruction
- **Robust Protocol**: Versioning, preamble synchronization, and error detection
- **Lossless Encoding**: Images are preserved exactly pixel-for-pixel
- **Large File Support**: Handles images up to 100,000×100,000 pixels
- **Cross-Platform**: Works on any system with ImageMagick

## 🚀 Quick Start

### Prerequisites
```bash
# Ubuntu/Debian
sudo apt-get install imagemagick libmagickwand-dev build-essential

# Fedora/RHEL
sudo dnf install ImageMagick-devel gcc make

# macOS
brew install imagemagick pkg-config
```

### Building
```bash
git clone https://github.com/dwip-the-dev/spic.git
cd spic
make
```

### Basic Usage
```bash
# Encode an image to audio
./spic_encode photo.jpg transmission.wav

# Decode audio back to image  
./spic_decode transmission.wav recovered.png
```

## 📁 Project Structure

```
spic
├── crc32.c
├── crc32.h
├── img_decoder.c
├── img_encoder.c
├── Makefile
├── README.md
├── spic_common.h
├── test_all_formats.sh
├── validate_spic.sh
├── wav.c
└── wav.h

11 files

```

## 🔧 Technical Details

### Audio Encoding
- **Sample Rate**: 44.1 kHz (CD quality)
- **Bit Rate**: 200 bps (configurable)
- **Frequencies**: 1200 Hz (bit 0), 2200 Hz (bit 1)
- **Modulation**: Binary FSK (Frequency Shift Keying)
- **Symbol Duration**: 5ms per bit (configurable)

### Protocol Format
```
[PREAMBLE: 4 bytes]     → 0xAA 0xAA 0xAA 0xAA
[VERSION: 4 bytes]      → Protocol version (currently 3)
[FORMAT: 4 bytes]       → 1=Grayscale, 2=RGB, 3=RGBA
[WIDTH: 4 bytes]        → Image width in pixels
[HEIGHT: 4 bytes]       → Image height in pixels
[CHANNELS: 4 bytes]     → 1, 3, or 4 channels
[DATA_SIZE: 8 bytes]    → Total pixel data size
[PIXEL_DATA: N bytes]   → Raw pixel data (row-major)
[CRC32: 4 bytes]        → CRC-32 of pixel data
[END_MARKER: 1 byte]    → 0x55
```

### Supported Image Formats
| Format | Channels | Alpha | Notes |
|--------|----------|-------|-------|
| Grayscale | 1 | No | 8-bit per pixel |
| RGB | 3 | No | 24-bit color |
| RGBA | 4 | Yes | 32-bit with transparency |

## 📊 Performance

| Image Size | Format | Audio Duration | WAV File Size |
|------------|--------|----------------|---------------|
| 64×64 | RGB | 8.2 minutes | ~24.7 MB |
| 128×128 | RGBA | 43.6 minutes | ~110 MB |
| 256×256 | RGB | 2.2 hours | ~660 MB |
| 512×512 | RGB | 8.7 hours | ~2.6 GB |

*Note: Duration based on default 200 bps. Can be adjusted in `spic_common.h`*

## 🧪 Testing

Run the comprehensive test suite:
```bash
# Create test images and run all validations
make test

# Run specific tests
make test-basic    # Basic functionality
make test-crc      # CRC integrity
make benchmark     # Performance test
```

Or use the provided test scripts:
```bash
./test_all_formats.sh      # Test all image formats
./validate_spic.sh         # Complete validation suite
```

## ⚙️ Configuration

Edit `spic_common.h` to adjust parameters:

```c
// Audio parameters
#define SAMPLE_RATE 44100      // Audio sample rate (Hz)
#define BIT_TONE_MS 5          // Duration of each bit in milliseconds
#define FREQ_0 1200.0          // Frequency for binary 0 (Hz)
#define FREQ_1 2200.0          // Frequency for binary 1 (Hz)

// Protocol
#define PROTOCOL_VERSION 3     // Protocol version
#define PREAMBLE_BYTE 0xAA     // Preamble byte value
#define PREAMBLE_LEN 4         // Preamble length in bytes
#define END_MARK 0x55          // End marker byte

// Performance
#define BUFFER_SAMPLES 44100   // Audio buffer size (1 second)
```

## 🔍 Advanced Usage

### Custom Bit Rate
To encode faster (but less robustly), reduce `BIT_TONE_MS`:
```c
// In spic_common.h
#define BIT_TONE_MS 2  // 500 bps (2.5x faster)
#define BIT_TONE_MS 1  // 1000 bps (5x faster)
```

### Integration with Other Tools
```bash
# Create spectrogram of encoded audio
sox transmission.wav -n spectrogram -o spectrogram.png

# Play the encoded audio
aplay transmission.wav

# Convert to MP3 (lossy, not recommended for decoding, dont do it unless you run an ahh 512mb HDD.)
ffmpeg -i transmission.wav transmission.mp3
```

## 🐛 Troubleshooting

### Common Issues

1. **"wand/MagickWand.h: No such file or directory"**
   ```bash
   # Install ImageMagick development libraries
   sudo apt-get install libmagickwand-dev
   ```

2. **Segmentation fault on encoding**
   - Ensure you renamed `crc32()` to `spic_crc32()` to avoid libpng conflict
   - Rebuild with `make clean && make`

3. **"Failed to read image"**
   - Check ImageMagick supports the format: `convert -list format`
   - Try converting to PNG first: `convert image.jpg image.png`

4. **Audio files too large**
   - Reduce `BIT_TONE_MS` in `spic_common.h`
   - Use smaller images or grayscale format

### Debug Mode
```bash
# Compile with debug symbols
make CFLAGS="-O0 -g" clean all

# Run with GDB
gdb ./spic_encode
(gdb) run input.jpg output.wav
```

## 📚 How It Works

### Encoding Process
1. Load image using ImageMagick
2. Detect format (RGB/RGBA/Grayscale)
3. Extract raw pixel data
4. Calculate CRC-32 checksum
5. Encode data as FSK audio tones:
   - Each bit becomes a sine wave tone
   - 0 → 1200 Hz, 1 → 2200 Hz
   - 5ms duration per bit
6. Write to WAV file with RIFF header

### Decoding Process
1. Read WAV file and extract samples
2. Detect preamble for synchronization
3. Decode header information
4. Use Goertzel algorithm to detect tones
5. Reconstruct pixel data bit-by-bit
6. Verify CRC-32 checksum
7. Create image from pixel data

## 🤝 Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests
5. Submit a pull request

### Development Setup
```bash
# Clone and setup
git clone https://github.com/dwip-the-dev/spic.git
cd spic

# Install development dependencies
sudo apt-get install imagemagick libmagickwand-dev valgrind

# Build and test
make
make test

# Run memory checks
valgrind --leak-check=full ./spic_encode test.png test.wav
```

## 📄 License

- **MIT License**

## 🙏 Acknowledgments

- **ImageMagick** for image processing capabilities
- **Goertzel Algorithm** for efficient tone detection
- **FSK Modulation** inspiration from early modem protocols
- **CRC-32** for robust error detection

## 📞 Support

- **Issues**: [GitHub Issues](https://github.com/dwip-the-dev/spic/issues)
- **Email**: dwipbiswas@yahoo.com  or  dwip@dwip.dedyn.io

## 🌟 Star History

[![Star History Chart](https://api.star-history.com/svg?repos=dwip-the-dev/spic&type=Date)](https://star-history.com/#dwip-the-dev/spic&Date)

---

**SPIC** - Because sometimes you need to fax an image through sound waves! 📠🔊🖼️
