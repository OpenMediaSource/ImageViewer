#include "imagetrace.h"

int g_imageTraceFlag;
TraceContext traceContext;
FuncPerformance funcPerformance;
int ImageTraceInit()
{
	g_imageTraceFlag = 0;
	char* env = getenv("TRACE_LOG");
	if (env)
	{
		traceContext.logFile_ = std::string(env);
		traceContext.logFileFd_ = std::ofstream(traceContext.logFile_);
		g_imageTraceFlag |= IMAGE_TRACE_FLAG_LOG;
	}
	env = getenv("TRACE_PARAMS");
	if (env)
	{
		traceContext.paramsFile_ = std::string(env);
		traceContext.paramsFileFd_ = std::ofstream(traceContext.paramsFile_);
		g_imageTraceFlag |= IMAGE_TRACE_FLAG_PARAMS;
	}
	env = getenv("TRACE_BUFFER");
	if (env)
	{
		traceContext.bufFile_ = std::string(env);
		traceContext.bufFileFd_ = std::ofstream(traceContext.bufFile_);
		g_imageTraceFlag |= IMAGE_TRACE_FLAG_BUFDATA;
	}
	env = getenv("TRACE_IMAGE");
	if (env)
	{
		traceContext.imageFile_ = std::string(env);
		traceContext.imageFileFd_ = std::ofstream(traceContext.imageFile_);
		g_imageTraceFlag |= IMAGE_TRACE_FLAG_IMGDATA;
	}
	env = getenv("TRACE_PERFORMANCE");
	if (env)
	{
		traceContext.perfFile_ = std::string(env);
		traceContext.perfFileFd_ = std::ofstream(traceContext.perfFile_);
		g_imageTraceFlag |= IMAGE_TRACE_FLAG_PERFORMANCE;
	}
	return 0;
}

#define TOSTR(enumCase) case enumCase: return #enumCase

const char* imageFuncStr(ImgFunction func)
{
	switch (func) {
		TOSTR(IMAGE_PROCESS_FUNC);
		TOSTR(IMAGE_TRANSFER_FUNC);
		TOSTR(IMAGE_SCALE_FUNC);
		TOSTR(IMAGE_ROTATION_FUNC);
		TOSTR(IMAGE_DENOISE_FUNC);
		TOSTR(IMAGE_SHARPEN_FUNC);
	default: break;
	}
	return "<unknown func>";
}

int ImageTraceProcessImage() {
	if (g_imageTraceFlag | IMAGE_TRACE_FLAG_LOG)
	{

	}
	if (g_imageTraceFlag | IMAGE_TRACE_FLAG_PARAMS)
	{

	}
	if (g_imageTraceFlag | IMAGE_TRACE_FLAG_BUFDATA)
	{

	}
	if (g_imageTraceFlag | IMAGE_TRACE_FLAG_IMGDATA)
	{

	}
	if (g_imageTraceFlag | IMAGE_TRACE_FLAG_PERFORMANCE)
	{

	}
	return 0;
}

