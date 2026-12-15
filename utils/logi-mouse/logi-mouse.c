/* Inspect and update the active onboard profile of a wired Logitech HID++ mouse. */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { REPORT_SIZE = 20, CHUNK_SIZE = 16, PROFILE_SIZE = 255, BUTTON_SIZE = 4 };

typedef struct {
    IOHIDDeviceRef device;
    uint8_t feature, request, reply[REPORT_SIZE], buffer[64];
    CFIndex reply_length;
    bool quiet;
} Mouse;

typedef struct {
    uint16_t sector;
    uint8_t format, button_count;
    uint8_t bytes[PROFILE_SIZE];
} Profile;

static const uint8_t forward_binding[BUTTON_SIZE] = {0x80, 0x01, 0x00, 0x10};

/* Sectors from 0x0100 are read-only factory profiles; they carry no checksum. */
static bool is_factory_sector(uint16_t sector) {
    return sector >= 0x0100;
}

static uint16_t read_u16(const uint8_t *data) {
    return (uint16_t)data[0] << 8 | data[1];
}

static uint16_t profile_crc(const uint8_t *data) {
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < PROFILE_SIZE - 2; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc << 1) ^ (crc & 0x8000 ? 0x1021 : 0);
    }
    return crc;
}

static void receive(void *context, IOReturn result, void *sender,
                    IOHIDReportType type, uint32_t id, uint8_t *report, CFIndex length) {
    (void)sender;
    (void)type;
    (void)id;
    Mouse *mouse = context;
    if (result != kIOReturnSuccess || length < 7 || length > REPORT_SIZE || report[1] != 0xff)
        return;
    if ((report[2] == mouse->feature && report[3] == mouse->request) ||
        (report[2] == 0xff && report[3] == mouse->feature && report[4] == mouse->request)) {
        mouse->reply_length = length;
        memcpy(mouse->reply, report, length);
        CFRunLoopStop(CFRunLoopGetCurrent());
    }
}

/* Send one HID++ request to the directly connected mouse and match its reply. */
static bool request(Mouse *mouse, uint8_t feature, uint8_t function,
                    const uint8_t *args, size_t length) {
    bool long_report = length > 3;
    mouse->feature = feature;
    mouse->request = function << 4 | 0x0e;
    mouse->reply_length = 0;
    uint8_t report[REPORT_SIZE] = {long_report ? 0x11 : 0x10, 0xff, feature, mouse->request};
    if (length) memcpy(report + 4, args, length);
    IOReturn sent = IOHIDDeviceSetReport(mouse->device, kIOHIDReportTypeOutput, report[0],
                                         report, long_report ? REPORT_SIZE : 7);
    if (sent != kIOReturnSuccess) {
        if (!mouse->quiet) fprintf(stderr, "Could not send HID++ request (0x%x).\n", sent);
        return false;
    }
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1, false);
    if (!mouse->reply_length) {
        if (!mouse->quiet) fprintf(stderr, "HID++ function %u timed out.\n", function);
        return false;
    }
    if (mouse->reply[2] == 0xff) {
        if (!mouse->quiet)
            fprintf(stderr, "HID++ function %u returned error 0x%02x.\n", function, mouse->reply[5]);
        return false;
    }
    return true;
}

static int onboard_feature(Mouse *mouse) {
    const uint8_t onboard_id[] = {0x81, 0x00};
    return request(mouse, 0, 0, onboard_id, sizeof onboard_id) ? mouse->reply[4] : 0;
}

static bool open_mouse(Mouse *mouse) {
    IOReturn status = IOHIDDeviceOpen(mouse->device, kIOHIDOptionsTypeNone);
    if (status != kIOReturnSuccess) {
        if (!mouse->quiet) fprintf(stderr, "Could not open the mouse (0x%x).\n", status);
        return false;
    }
    IOHIDDeviceRegisterInputReportCallback(mouse->device, mouse->buffer, sizeof mouse->buffer,
                                           receive, mouse);
    IOHIDDeviceScheduleWithRunLoop(mouse->device, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    return true;
}

static void close_mouse(Mouse *mouse) {
    IOHIDDeviceUnscheduleFromRunLoop(mouse->device, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    IOHIDDeviceClose(mouse->device, kIOHIDOptionsTypeNone);
}

static uint32_t numeric_property(IOHIDDeviceRef device, CFStringRef key) {
    CFTypeRef value = IOHIDDeviceGetProperty(device, key);
    uint32_t number = 0;
    if (value && CFGetTypeID(value) == CFNumberGetTypeID())
        CFNumberGetValue(value, kCFNumberSInt32Type, &number);
    return number;
}

static void device_id(IOHIDDeviceRef device, char id[14]) {
    snprintf(id, 14, "%04x@%08x",
             numeric_property(device, CFSTR(kIOHIDProductIDKey)) & 0xffff,
             numeric_property(device, CFSTR(kIOHIDLocationIDKey)));
}

static CFSetRef wired_logitech_interfaces(IOHIDManagerRef manager) {
    const int vendor = 0x046d, page = 0xff00;
    const void *keys[] = {CFSTR(kIOHIDVendorIDKey), CFSTR(kIOHIDPrimaryUsagePageKey),
                          CFSTR(kIOHIDTransportKey)};
    CFNumberRef vendor_id = CFNumberCreate(NULL, kCFNumberIntType, &vendor);
    CFNumberRef usage_page = CFNumberCreate(NULL, kCFNumberIntType, &page);
    const void *values[] = {vendor_id, usage_page, CFSTR("USB")};
    CFDictionaryRef matching = CFDictionaryCreate(NULL, keys, values, 3,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOHIDManagerSetDeviceMatching(manager, matching);
    CFRelease(matching);
    CFRelease(usage_page);
    CFRelease(vendor_id);
    return IOHIDManagerCopyDevices(manager);
}

static bool read_sector(Mouse *mouse, uint8_t feature, uint16_t sector, uint8_t *bytes) {
    for (size_t start = 0; start < PROFILE_SIZE; start += CHUNK_SIZE) {
        size_t offset = start + CHUNK_SIZE <= PROFILE_SIZE ? start : PROFILE_SIZE - CHUNK_SIZE;
        const uint8_t args[] = {sector >> 8, sector & 0xff, offset >> 8, offset & 0xff};
        if (!request(mouse, feature, 5, args, sizeof args) || mouse->reply_length != REPORT_SIZE)
            return false;
        memcpy(bytes + offset, mouse->reply + 4, CHUNK_SIZE);
    }
    return true;
}

static bool load_active_profile(Mouse *mouse, uint8_t feature, Profile *profile) {
    if (!request(mouse, feature, 0, NULL, 0) || mouse->reply_length != REPORT_SIZE) return false;
    const uint8_t *info = mouse->reply + 4;
    profile->format = info[1];
    profile->button_count = info[5];
    if (info[0] != 1 || profile->format < 2 || profile->format > 5 ||
        read_u16(info + 7) != PROFILE_SIZE || !profile->button_count || profile->button_count > 16) {
        fputs("Unsupported onboard profile layout.\n", stderr);
        return false;
    }
    if (!request(mouse, feature, 2, NULL, 0)) return false;
    if (mouse->reply[4] != 1) {
        fputs("The mouse is in host mode. Select its onboard profile first.\n", stderr);
        return false;
    }
    if (!request(mouse, feature, 4, NULL, 0)) return false;
    profile->sector = read_u16(mouse->reply + 4);
    if (!profile->sector || profile->sector == 0xffff) {
        fputs("The mouse reported no active profile.\n", stderr);
        return false;
    }
    if (!read_sector(mouse, feature, profile->sector, profile->bytes)) return false;
    if (!is_factory_sector(profile->sector) &&
        profile_crc(profile->bytes) != read_u16(profile->bytes + PROFILE_SIZE - 2)) {
        fputs("The active profile checksum failed.\n", stderr);
        return false;
    }
    return true;
}

static void describe_binding(const uint8_t *binding) {
    printf("%02x %02x %02x %02x  ", binding[0], binding[1], binding[2], binding[3]);
    if ((binding[0] == 0xff && binding[1] == 0xff && binding[2] == 0xff && binding[3] == 0xff) ||
        ((binding[0] == 0x90 || binding[0] == 0x80) && binding[1] == 0)) {
        puts("No action");
    } else if (binding[0] == 0x80 && binding[1] == 1) {
        switch (read_u16(binding + 2)) {
            case 1: puts("Left click"); break;
            case 2: puts("Right click"); break;
            case 4: puts("Middle click"); break;
            case 8: puts("Back (Button 4)"); break;
            case 16: puts("Forward (Button 5)"); break;
            default: printf("Mouse button mask 0x%04x\n", read_u16(binding + 2));
        }
    } else if (binding[0] == 0x80 && binding[1] == 2) {
        printf("Keyboard usage 0x%02x, modifier mask 0x%02x\n", binding[3], binding[2]);
    } else if (binding[0] == 0x80 && binding[1] == 3) {
        printf("Consumer usage 0x%04x\n", read_u16(binding + 2));
    } else if (binding[0] == 0x90) {
        if (binding[1] == 5) puts("Cycle DPI");
        else printf("Mouse function 0x%02x\n", binding[1]);
    } else {
        puts("Other binding");
    }
}

static void dump_bindings(const Profile *profile) {
    printf("Active onboard sector 0x%04x (format %u, %s)\n", profile->sector, profile->format,
           is_factory_sector(profile->sector) ? "factory profile, read-only" : "checksum verified");
    const char *names[] = {"Normal bindings", "G-Shift bindings"};
    for (size_t layer = 0; layer < 2; layer++) {
        puts(names[layer]);
        for (size_t slot = 0; slot < profile->button_count; slot++) {
            printf("  %2zu  ", slot + 1);
            describe_binding(profile->bytes + 32 + layer * 64 + slot * BUTTON_SIZE);
        }
    }
}

/* Write one existing user sector. The caller verifies it by reading it back. */
static bool write_sector(Mouse *mouse, uint8_t feature, uint16_t sector, const uint8_t *bytes) {
    const uint8_t start[] = {sector >> 8, sector & 0xff, 0, 0, 0, PROFILE_SIZE};
    if (!request(mouse, feature, 6, start, sizeof start)) return false;
    for (size_t offset = 0; offset < PROFILE_SIZE; offset += CHUNK_SIZE) {
        size_t length = PROFILE_SIZE - offset < CHUNK_SIZE ? PROFILE_SIZE - offset : CHUNK_SIZE;
        if (!request(mouse, feature, 7, bytes + offset, length)) return false;
    }
    return request(mouse, feature, 8, NULL, 0);
}

static bool backup_profile(const Profile *profile, const char *id) {
    const char *directory = getenv("LOGI_MOUSE_BACKUP_DIR");
    char path[4096];
    int length = directory ? snprintf(path, sizeof path, "%s/%s-sector%04x-XXXXXX",
                                      directory, id, profile->sector) : -1;
    if (length < 0 || (size_t)length >= sizeof path) return false;
    int fd = mkstemp(path);
    if (fd < 0) {
        perror("Creating profile backup");
        return false;
    }
    bool saved = write(fd, profile->bytes, PROFILE_SIZE) == PROFILE_SIZE && fsync(fd) == 0;
    int closed = close(fd);
    if (!saved || closed != 0) {
        fprintf(stderr, "Could not save the backup at %s.\n", path);
        return false;
    }
    printf("Saved backup: %s\n", path);
    return true;
}

static bool restore_binding(const char *path, const Profile *profile, size_t offset,
                            uint8_t *updated) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        perror(path);
        return false;
    }
    uint8_t backup[PROFILE_SIZE];
    size_t length = fread(backup, 1, sizeof backup, file);
    bool valid = length == sizeof backup && fgetc(file) == EOF && !ferror(file) &&
                 profile_crc(backup) == read_u16(backup + PROFILE_SIZE - 2);
    fclose(file);
    if (!valid || memcmp(backup, profile->bytes, offset) ||
        memcmp(backup + offset + BUTTON_SIZE, profile->bytes + offset + BUTTON_SIZE,
               PROFILE_SIZE - 2 - offset - BUTTON_SIZE)) {
        fputs("The backup failed validation or differs outside the selected binding.\n", stderr);
        return false;
    }
    memcpy(updated + offset, backup + offset, BUTTON_SIZE);
    return true;
}

static bool change_binding(Mouse *mouse, uint8_t feature, const Profile *profile, const char *id,
                           const char *slot_text, bool dry_run, const char *restore_path) {
    char *end;
    errno = 0;
    unsigned long slot = strtoul(slot_text, &end, 10);
    if (errno || end == slot_text || *end || !slot || slot > profile->button_count) {
        fprintf(stderr, "Choose a slot from 1 to %u.\n", profile->button_count);
        return false;
    }
    size_t offset = 32 + (slot - 1) * BUTTON_SIZE;
    uint8_t updated[PROFILE_SIZE];
    memcpy(updated, profile->bytes, sizeof updated);
    if (restore_path) {
        if (!restore_binding(restore_path, profile, offset, updated)) return false;
    } else {
        memcpy(updated + offset, forward_binding, BUTTON_SIZE);
    }
    printf("Slot %lu current: ", slot);
    describe_binding(profile->bytes + offset);
    if (!memcmp(updated + offset, profile->bytes + offset, BUTTON_SIZE)) {
        puts("The requested binding is already programmed.");
        return true;
    }
    printf("Slot %lu proposed: ", slot);
    describe_binding(updated + offset);
    if (dry_run) return true;
    if (slot <= 3) {
        fputs("Slots 1 to 3 are reserved for the primary mouse buttons.\n", stderr);
        return false;
    }
    if (is_factory_sector(profile->sector)) {
        fputs("The active profile is a factory profile. Activate a writable user profile first.\n", stderr);
        return false;
    }
    if (!backup_profile(profile, id)) return false;
    uint16_t crc = profile_crc(updated);
    updated[PROFILE_SIZE - 2] = crc >> 8;
    updated[PROFILE_SIZE - 1] = crc & 0xff;
    uint8_t readback[PROFILE_SIZE];
    Profile latest;
    if (!load_active_profile(mouse, feature, &latest) || latest.sector != profile->sector ||
        memcmp(latest.bytes, profile->bytes, sizeof latest.bytes)) {
        fputs("The active profile changed before the write. Try again.\n", stderr);
        return false;
    }
    bool committed = write_sector(mouse, feature, profile->sector, updated);
    if (!read_sector(mouse, feature, profile->sector, readback)) {
        fputs("The write could not be verified. Keep the backup.\n", stderr);
        return false;
    }
    if (!memcmp(readback, updated, sizeof readback)) {
        puts("Verified the updated onboard profile.");
        return true;
    }
    if (!memcmp(readback, profile->bytes, sizeof readback)) {
        fputs("The original profile is still present.\n", stderr);
        return false;
    }
    if (committed && write_sector(mouse, feature, profile->sector, profile->bytes) &&
        read_sector(mouse, feature, profile->sector, readback) &&
        !memcmp(readback, profile->bytes, sizeof readback)) {
        fputs("The update failed verification. Restored the original profile.\n", stderr);
    } else {
        fputs("The write failed verification. Keep the backup.\n", stderr);
    }
    return false;
}

static void print_device(IOHIDDeviceRef device, const char *id) {
    char name[256] = "Logitech USB mouse";
    CFTypeRef value = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductKey));
    if (value && CFGetTypeID(value) == CFStringGetTypeID())
        CFStringGetCString(value, name, sizeof name, kCFStringEncodingUTF8);
    printf("%s\t%s\n", id, name);
}

int main(int argc, char **argv) {
    bool list = argc == 2 && !strcmp(argv[1], "list");
    bool dump = argc == 3 && !strcmp(argv[1], "dump");
    bool set = argc >= 4 && !strcmp(argv[1], "set-forward");
    bool dry_run = argc == 5 && !strcmp(argv[4], "--dry-run");
    const char *restore = argc == 6 && !strcmp(argv[4], "--restore") ? argv[5] : NULL;
    if (!(list || dump || (set && (argc == 4 || dry_run || restore)))) {
        fputs("Usage: list-devices | dump-bindings DEVICE | set-forward DEVICE SLOT [--dry-run | --restore BACKUP]\n",
              stderr);
        return 2;
    }

    IOHIDManagerRef manager = IOHIDManagerCreate(NULL, kIOHIDOptionsTypeNone);
    CFSetRef devices = wired_logitech_interfaces(manager);
    CFIndex count = devices ? CFSetGetCount(devices) : 0;
    const void **matches = count ? calloc((size_t)count, sizeof *matches) : NULL;
    if (count && !matches) return 1;
    if (matches) CFSetGetValues(devices, matches);

    int result = 1;
    bool selected = false;
    for (CFIndex i = 0; i < count; i++) {
        Mouse mouse = {.device = (IOHIDDeviceRef)matches[i], .quiet = list};
        char id[14];
        device_id(mouse.device, id);
        if (!list && strcmp(id, argv[2])) continue;
        selected = true;
        if (!open_mouse(&mouse)) continue;
        int feature = onboard_feature(&mouse);
        if (feature && list) {
            print_device(mouse.device, id);
            result = 0;
        } else if (feature) {
            Profile profile;
            if (load_active_profile(&mouse, feature, &profile)) {
                if (dump) {
                    dump_bindings(&profile);
                    result = 0;
                } else if (change_binding(&mouse, feature, &profile, id, argv[3], dry_run, restore)) {
                    result = 0;
                }
            }
        } else if (!list) {
            fputs("The selected device did not report HID++ onboard profiles.\n", stderr);
        }
        close_mouse(&mouse);
        if (!list) break;
    }
    if (list && result != 0) fputs("No wired Logitech mice with onboard profiles found.\n", stderr);
    if (!list && !selected) fputs("Device not found. Run list-devices again.\n", stderr);
    free(matches);
    if (devices) CFRelease(devices);
    CFRelease(manager);
    return result;
}
