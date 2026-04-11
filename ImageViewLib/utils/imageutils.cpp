#include <map>
#include <vector>
#include <math.h>
#include <assert.h>
#include <malloc.h>
#include <string.h>

#include "log.h"
#include "imageutils.h"
#include "imagetiff.h"
#include "imagebmp.h"
#include "imageppm.h"
#include "imagejpg.h"
#ifdef _WIN32
#define F_OK 0
#endif

int readFileToMem(const char* filename, int size, unsigned char* image)
{
	if (image == nullptr)
	{
		LOGI("image ptr is null");
		return -1;
	}

	if (access(filename, F_OK))
	{
		LOGE("file %s not exsist", filename);
		return -1;
	}
	FILE* fd = fopen(filename, "rb");
	if (fd == NULL)
	{
		LOGE("open failed!");
		exit(1);
	}
	size_t read_size = fread(image, size, 1, fd);
	if (read_size < 0)
	{
		LOGI("read file %s failed", filename);
		return -2;
	}
	fclose(fd);
	return 0;
}
int writeMemToFile(const char* filename, int size, unsigned char* image)
{
	if (image == nullptr)
	{
		LOGE("image ptr is null");
		return -1;
	}
	FILE* fd = fopen(filename, "wb");
	if (fd == NULL)
	{
		LOGE("open file %s failed!", filename);
		exit(1);
	}
	size_t write_size = fwrite(image, size, 1, fd);
	if (write_size < 0)
	{
		LOGE("write file %s failed", filename);
		return -2;
	}
	fclose(fd);
	return 0;
}

std::string getFileExtension(const std::string& filename) {
    size_t lastSlash = filename.find_last_of("/\\");
    size_t lastDot = filename.find_last_of('.');
    if (lastDot == std::string::npos) {
        return "";
    }
    if (lastSlash != std::string::npos && lastDot < lastSlash) {
        return "";
    }
    size_t nameStart = (lastSlash == std::string::npos) ? 0 : lastSlash + 1;
    if (lastDot == nameStart) {
        return "";
    }
    return filename.substr(lastDot + 1);
}
unsigned long getCurrentTime()
{
#ifdef __linux__
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000000 + tv.tv_usec;
#else
	FILETIME file_time;
	GetSystemTimeAsFileTime(&file_time);
	ULARGE_INTEGER ularge;
	ularge.LowPart = file_time.dwLowDateTime;
	ularge.HighPart = file_time.dwHighDateTime;
	return (ularge.QuadPart - 116444736000000000ULL) / 10000;
#endif
}