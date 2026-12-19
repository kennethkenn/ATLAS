// main.c

#include "fat32.h"
#include <errno.h>
#include <string.h>
#include <libgen.h> // For basename

// Helper function to print detailed error messages
static void print_error(const char* operation, const char* path) {
    fprintf(stderr, "%s failed for %s: %s\n", operation, path, strerror(errno));
}

// Helper function to check if read data matches written data
static int verify_content(const char* expected, size_t expected_len, const void* actual, size_t actual_len) {
    if (expected_len != actual_len) {
        printf("Content length mismatch: expected %zu, got %zu\n", expected_len, actual_len);
        return 0;
    }
    if (memcmp(expected, actual, expected_len) != 0) {
        printf("Content mismatch\n");
        return 0;
    }
    return 1;
}

int main(int argc, char* argv[]) {

    char filename[] = "../../drive.img";
    // Check if image file exists
    FILE* test_file = fopen(filename, "rb");
    if (!test_file) {
        print_error("Opening image file", filename);
        return 1;
    }
    fclose(test_file);

    // Mount the FAT32 volume
    FAT32Volume* vol = mount_fat32(filename);
    if (!vol) {
        print_error("Mounting FAT32 volume", filename);
        return 1;
    }

    printf("\n=== Test 1: List root directory ===\n");
    list_directory(vol, "/");

    printf("\n=== Test 2: Create directory /TESTDIR ===\n");
    if (create_directory(vol, "/TESTDIR")) {
        printf("Created /TESTDIR\n");
    } else {
        printf("Failed to create /TESTDIR\n");
    }

    printf("\n=== Test 3: Write file /TESTDIR/HELLO.TXT ===\n");
    const char* content = "Hello, FAT32!";
    size_t content_len = strlen(content);
    if (write_file(vol, "/TESTDIR/HELLO.TXT", content, content_len)) {
        printf("Wrote %zu bytes to /TESTDIR/HELLO.TXT\n", content_len);
    } else {
        printf("Failed to write /TESTDIR/HELLO.TXT\n");
    }

    printf("\n=== Test 4: Read file /TESTDIR/HELLO.TXT ===\n");
    void* buffer = NULL;
    size_t size = 0;
    if (read_file(vol, "/TESTDIR/HELLO.TXT", &buffer, &size)) {
        printf("Read %zu bytes: %.*s\n", size, (int)size, (char*)buffer);
        if (verify_content(content, content_len, buffer, size)) {
            printf("Content verification passed\n");
        } else {
            printf("Content verification failed\n");
        }
        free(buffer);
    } else {
        printf("Failed to read /TESTDIR/HELLO.TXT\n");
    }

    printf("\n=== Test 5: List /TESTDIR ===\n");
    list_directory(vol, "/TESTDIR");

    printf("\n=== Test 6: Write empty file /TESTDIR/EMPTY.TXT ===\n");
    if (write_file(vol, "/TESTDIR/EMPTY.TXT", NULL, 0)) {
        printf("Wrote empty file /TESTDIR/EMPTY.TXT\n");
    } else {
        printf("Failed to write /TESTDIR/EMPTY.TXT\n");
    }

    printf("\n=== Test 7: Read empty file /TESTDIR/EMPTY.TXT ===\n");
    buffer = NULL;
    size = 0;
    if (read_file(vol, "/TESTDIR/EMPTY.TXT", &buffer, &size)) {
        printf("Read %zu bytes\n", size);
        if (size == 0 && buffer == NULL) {
            printf("Empty file verification passed\n");
        } else {
            printf("Empty file verification failed\n");
        }
        free(buffer);
    } else {
        printf("Failed to read /TESTDIR/EMPTY.TXT\n");
    }

    printf("\n=== Test 8: Create nested directory /TESTDIR/SUBDIR ===\n");
    if (create_directory(vol, "/TESTDIR/SUBDIR")) {
        printf("Created /TESTDIR/SUBDIR\n");
    } else {
        printf("Failed to create /TESTDIR/SUBDIR\n");
    }

    printf("\n=== Test 9: Write large file /TESTDIR/LARGE.TXT ===\n");
    char* large_content = malloc(1024 * 1024); // 1MB
    if (large_content) {
        memset(large_content, 'A', 1024 * 1024);
        large_content[1024 * 1024 - 1] = '\0';
        if (write_file(vol, "/TESTDIR/LARGE.TXT", large_content, 1024 * 1024)) {
            printf("Wrote 1MB to /TESTDIR/LARGE.TXT\n");
        } else {
            printf("Failed to write /TESTDIR/LARGE.TXT\n");
        }
        free(large_content);
    } else {
        printf("Failed to allocate memory for large file test\n");
    }

    printf("\n=== Test 10: Invalid filename test ===\n");
    if (!write_file(vol, "/TESTDIR/TOOLONGFILENAME.TXT", content, content_len)) {
        printf("Correctly rejected invalid filename /TESTDIR/TOOLONGFILENAME.TXT\n");
    } else {
        printf("Failed to reject invalid filename\n");
    }

    printf("\n=== Test 11: Invalid path test ===\n");
    list_directory(vol, "/NONEXISTENT");

    // Unmount the volume
    unmount_fat32(vol);
    printf("\n=== Tests completed ===\n");
    return 0;
}
