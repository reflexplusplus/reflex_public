#pragma once

#include "system/[require].h"

#ifndef REFLEX_INCLUDE_UI
#define REFLEX_INCLUDE_UI 1
#endif

#include "system/preprocessor.h"

#include "system/module.h"

#include "system/types.h"
#include "system/math.h"
#include "system/simd.h"
#include "system/defines.h"

#include "system/dynamic_library.h"
#include "system/thread.h"
#include "system/process.h"
#include "system/byte_stream.h"
#include "system/file_handle.h"
#include "system/http.h"
#include "system/disk_iterator.h"
#include "system/directory_iterator.h"
#include "system/functions.h"

#include "system/dialog.h"
#include "system/window.h"
#include "system/status_item.h"
#include "system/renderer.h"

#include "system/audio.h"
#include "system/midi.h"

#include "system/entry/console.h"		//framework: console/cmd line app
#include "system/entry/app.h"			//framework: ui app (on macos, if no view_ctr then 'accessory' app)
#include "system/entry/audioplugin.h"	//framework: clap/vst/au/aax plugin + standalone

#include "system/extensions/secret_storage.h"
#include "system/extensions/socket.h"
