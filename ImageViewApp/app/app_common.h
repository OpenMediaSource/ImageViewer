#ifndef IMAGEVIEWER_APP_COMMON_H
#define IMAGEVIEWER_APP_COMMON_H

#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif

#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "imgui_impl_opengl3_loader.h"
#include "imgui_internal.h"
#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "zoomableImage/imgui_zoomable_image.h"
#include "memoryEditor/imgui_memory_editor.h"
#include "imgInspect/imgInspect.h"
#include "imGuiNotify/imgui_notify.h"
#include "imGuiNotify/tahoma.h"

#include "app.h"
#include "app_links.h"
#include "batch_convert.h"
#include "batch_post.h"
#include "batch_rename.h"
#include "batch_scale.h"
#include "batch_watermark.h"
#include "compare.h"
#include "file_dialog_utils.h"
#include "format_scope.h"
#include "hdr2sdr.h"
#include "i18n.h"
#include "image_gl.h"
#include "image_loader.h"
#include "platform_paths.h"
#include "plugin_license.h"
#include "restore.h"
#include "sdr2hdr.h"
#include "split.h"
#include "superres.h"
#include "version.h"
#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "job_utils.h"
#include "log.h"
#include "perfstat.h"
#include "imagedefines.h"
#include "imageplugin_client.h"
#include "imageplugin/types.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#endif

#if defined(_MSC_VER)
#pragma warning (disable: 4127)
#pragma warning (disable: 4996)
#pragma warning (disable: 26451)
#endif

#if IMGUI_VERSION_NUM >= 19263
namespace ImGui { extern IMGUI_API void DemoMarker(const char* file, int line, const char* section); }
#define IMGUI_APP_MARKER(section)  do { ImGui::DemoMarker(__FILE__, __LINE__, section); } while (0)
#endif

#define IM_MIN(A, B)            (((A) < (B)) ? (A) : (B))
#define IM_MAX(A, B)            (((A) >= (B)) ? (A) : (B))
#define IM_CLAMP(V, MN, MX)     ((V) < (MN) ? (MN) : (V) > (MX) ? (MX) : (V))

#endif
