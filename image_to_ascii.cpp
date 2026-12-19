#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdio.h>
#include <vector>
#include <zconf.h>
#include <zlib.h>
#include <string>

using namespace std;

#define MAX_SIZE 10485760

uint32_t changeEndianness32(uint32_t val)
{
    return (val << 24) |
    ((val <<  8) & 0x00ff0000) |
    ((val >>  8) & 0x0000ff00) |
    ((val >> 24) & 0x000000ff);
}

uint8_t paethPredictor(int a, int b, int c)
{
    int p = a + b - c;
    int pa = abs(p - a);
    int pb = abs(p - b);
    int pc = abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

#define CHUNK 16384

int main(int argc, char *argv[])
{
    string path = "image.png";
    if (argc == 2)
        path = argv[1];
    else
    {
        printf("Please provide the path.\n");
        return 1;
    }

    FILE* image = fopen(path.c_str(), "rb");

    if (image == NULL){
        printf("Unable to open file.");
        return 1;
    }

    int cnt = 1;
    char str[11];
    uint8_t bytes[MAX_SIZE];
    int size = fread(bytes, 1, MAX_SIZE, image);
    if (size == MAX_SIZE) {
        printf("max size reached\n");
        return 1;
    }

    for (int i = 0; i < size; i++)
    {
        // printf("%02X ", (unsigned char)bytes[i]);
        str[(cnt-1)%10] = (char)((bytes[i] < 'A' || bytes[i] > 'z') ? '.' : bytes[i]);
        if (!(cnt % 10)) {
            // printf("\t%s\n", str);
        }
        bytes[cnt-1] = bytes[i];
        cnt++;
    }

    printf("\n\nsize = %d\n", size);

    // skipping the header then read the width and height
    uint32_t width = changeEndianness32(*(uint32_t*)(bytes + 16));
    uint32_t height = changeEndianness32(*(uint32_t*)(bytes + 20));
    uint8_t pixelSize;
    switch (bytes[25])
    {
        case 0:
            pixelSize = bytes[24]; // grayscale
            break;
        case 2:
            pixelSize = bytes[24] * 3; // rgb
            break;
        case 4:
            pixelSize = bytes[24] * 2; // grayscale with alpha
            break;
        case 6:
            pixelSize = bytes[24] * 4; // rgba
            break;
        default:
            printf("color type %d is not supported yet", bytes[17]);
            return 1;
    }

    printf("pixel size = %d\n", pixelSize);
    printf("width = %d, height = %d\n\n", width, height);

    // printf("IDAT->%d, IEND->%d\n\n", 'IDAT', 'IEND');
    cnt = 33; // 8 for the header, 4 for length of IHRD, 4 for "IHDR", 13 for the IHDR content, 4 for the checksum of IHDR chunk

    vector<uint8_t> idatData;
    uint32_t grayImage[height][width];
    while (cnt < size)
    {
        uint32_t chunkSize = changeEndianness32(*(uint32_t*)(bytes + cnt));
        cnt += 4;
        uint32_t chunkType = changeEndianness32(*(uint32_t*)(bytes + cnt));
        cnt += 4;
        if (chunkType == 'IEND')
        {
            printf("END OF THE IMAGE\n");
            break;
        }

        switch (chunkType)
        {
            case 'IDAT':
            {
                idatData.insert(idatData.end(), bytes + cnt, bytes + cnt + chunkSize);
                printf("compressed data chunk size = %d\n", chunkSize);
            }
            break;
            default:
                printf("UNKNOWN CHUNK\n");
        }
        // skipping the checksum
        cnt += chunkSize + 4;
    }

    printf("total compressed data size = %zu\n", idatData.size());

    uLong infSize = MAX_SIZE;
    uint8_t infData[infSize];
    int res = uncompress(infData, &infSize, idatData.data(), idatData.size());
    if (res != Z_OK)
    {
        printf("uncompress failed with code %d\n", res);
        return 1;
    }
    printf("uncompressed filtered data size = %ld\n", infSize);

    int sizeOfScanline = (width * pixelSize/8 + 1);
    int numberOfScanlines = infSize/sizeOfScanline;
    printf("size of scanlines  = %d\n", sizeOfScanline);
    printf("number of scanlines  = %d\n\n", numberOfScanlines);

    // this should be handled for pixels less than byte
    int valsPerPixel = pixelSize/8;

    uint8_t unfiltered[numberOfScanlines][sizeOfScanline-1];
    for (int i = 0; i < numberOfScanlines; i++)
    {
        uint8_t filter = infData[i*sizeOfScanline];
        for (int j = 0; j < sizeOfScanline-1; j++)
        {
            uint8_t x = infData[i*sizeOfScanline + j + 1];
            uint8_t a = (j < valsPerPixel) ? 0 : unfiltered[i][j - valsPerPixel];
            uint8_t b = (i == 0) ? 0 : unfiltered[i - 1][j];
            uint8_t c = (i == 0 || j < valsPerPixel) ? 0 : unfiltered[i - 1][j - valsPerPixel];

            switch (filter)
            {
                case 0:
                    unfiltered[i][j] = x;
                    break;
                case 1:
                    unfiltered[i][j] = x + a;
                    break;
                case 2:
                    unfiltered[i][j] = x + b;
                    break;
                case 3:
                    unfiltered[i][j] = x + ((a + b) / 2);
                    break;
                case 4:
                    unfiltered[i][j] = x + paethPredictor(a, b, c);
                    break;
                default:
                    printf("unknown filtering method: %d\n", filter);
                    return 1;
            }
        }
    }

    printf("values per pixel = %d\n", valsPerPixel);
    for (int i = 0; i < height; i++)
    {
        for (int j = 0; j < width; j++)
        {
            uint32_t val = 0;
            // TODO: we are skipping alpha here (this should not be hardcoded lol)
            for (int k = 0; k < valsPerPixel; k++)
            {
                val += unfiltered[i][j*valsPerPixel + k];
            }
            grayImage[i][j] = val/valsPerPixel;
        }
    }

    long double maxVal = 0;
    uint32_t resizedImage[64][64] = {0};
    for (int i = 0; i < height; i++)
    {
        for (int j = 0; j < width; j++)
        {
            int ri = (i * 64) / height;
            int rj = (j * 64) / width;
            resizedImage[ri][rj] += grayImage[i][j];
            maxVal = max(maxVal, (long double)resizedImage[ri][rj]);
        }
    }

    printf("%Lf\n\n", maxVal);

    for (int i = 0; i < 64; i++)
    {
        for (int j = 0; j < 64; j++)
        {
            resizedImage[i][j] = (long double)(resizedImage[i][j]/maxVal) * 255;
        }
    }
    for (int i = 0; i < 64; i++)
    {
        for (int j = 0; j < 64; j++)
        {
            char c;
            switch (resizedImage[i][j]) {
                case 0 ... 63:
                    c = '#';
                    break;
                case 64 ... 127:
                    c = '&';
                    break;
                case 128 ... 191:
                    c = 'h';
                    break;
                case 192 ... 255:
                    c = '.';
                    break;
            }
            printf("%c", c);
        }
        printf("\n");
    }
}
