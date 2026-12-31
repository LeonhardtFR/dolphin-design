#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

/* Qt 6 returns QString and QMimeType through caller-owned result storage. */
typedef void *(*item_result)(void *result, const void *item);
typedef bool (*item_flag)(const void *item);
typedef void (*mime_destructor)(void *mime);

static item_result original_icon;
static item_result determine_type;
static item_flag original_known, final_icon_known, is_local, is_directory, is_remote;
static mime_destructor destroy_type;
static pthread_t main_thread;
static bool enabled;
static unsigned resolved_folders;
static pthread_once_t symbols_once = PTHREAD_ONCE_INIT;
static _Thread_local bool resolving;

static void resolve_symbols(void)
{
    original_icon = (item_result)dlsym(RTLD_NEXT, "_ZNK9KFileItem8iconNameEv");
    determine_type = (item_result)dlsym(RTLD_NEXT, "_ZNK9KFileItem17determineMimeTypeEv");
    original_known = (item_flag)dlsym(RTLD_NEXT, "_ZNK9KFileItem15isMimeTypeKnownEv");
    final_icon_known = (item_flag)dlsym(RTLD_NEXT, "_ZNK9KFileItem16isFinalIconKnownEv");
    is_local = (item_flag)dlsym(RTLD_NEXT, "_ZNK9KFileItem11isLocalFileEv");
    is_directory = (item_flag)dlsym(RTLD_NEXT, "_ZNK9KFileItem5isDirEv");
    is_remote = (item_flag)dlsym(RTLD_NEXT, "_ZNK9KFileItem17isOnRemoteStorageEv");
    destroy_type = (mime_destructor)dlsym(RTLD_NEXT, "_ZN9QMimeTypeD1Ev");
}

__attribute__((constructor)) static void initialize(void)
{
    /* Make the overlay local to Dolphin, including when it launches another app. */
    const char *inherited = getenv("DOLPHIN_INHERITED_PRELOAD");
    if (!inherited)
        return;
    main_thread = pthread_self();
    enabled = true;
    if (*inherited)
        setenv("LD_PRELOAD", inherited, 1);
    else
        unsetenv("LD_PRELOAD");
    unsetenv("DOLPHIN_INHERITED_PRELOAD");
}

/* Check the real KIO entry points, not our own interposed symbols. */
__attribute__((visibility("default")))
bool dolphin_design_folder_api(void)
{
    pthread_once(&symbols_once, resolve_symbols);
    return original_icon && original_known;
}

static void resolve_local_folder(const void *item)
{
    /* Bound synchronous metadata work to the folders seen near startup. */
    const unsigned startup_folder_budget = 64;
    if (!enabled || resolving || !pthread_equal(main_thread, pthread_self()) || !determine_type || !destroy_type ||
        !final_icon_known || !is_local || !is_directory || !is_remote || resolved_folders >= startup_folder_budget ||
        final_icon_known(item) || !is_local(item) || !is_directory(item) || is_remote(item))
        return;

    _Alignas(max_align_t) unsigned char mime_type[64];
    ++resolved_folders;
    resolving = true;
    determine_type(mime_type, item);
    destroy_type(mime_type);
    resolving = false;
}

__attribute__((visibility("default")))
void *folder_icon(void *result, const void *item) __asm__("_ZNK9KFileItem8iconNameEv");
void *folder_icon(void *result, const void *item)
{
    pthread_once(&symbols_once, resolve_symbols);
    resolve_local_folder(item);
    return original_icon(result, item);
}

__attribute__((visibility("default")))
bool folder_icon_mime_known(const void *item) __asm__("_ZNK9KFileItem15isMimeTypeKnownEv");
bool folder_icon_mime_known(const void *item)
{
    pthread_once(&symbols_once, resolve_symbols);
    resolve_local_folder(item);
    return original_known(item);
}
