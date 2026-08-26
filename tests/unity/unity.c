#include "unity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

UnityStorage_t Unity;

void UnityBegin(const char *filename) {
    Unity.TestFile = filename;
    Unity.CurrentTestName = NULL;
    Unity.CurrentTestLineNumber = 0;
    Unity.NumberOfTests = 0;
    Unity.TestFailures = 0;
    Unity.TestIgnores = 0;
    Unity.CurrentTestFailed = 0;
    Unity.CurrentTestIgnored = 0;
    printf("\n=== Unity Test Suite: %s ===\n", filename);
}

int UnityEnd(void) {
    printf("-----------------------\n");
    printf("%u Tests %u Failures %u Ignored\n",
           Unity.NumberOfTests, Unity.TestFailures, Unity.TestIgnores);
    if (Unity.TestFailures == 0) {
        printf("OK\n\n");
        return 0;
    } else {
        printf("FAIL\n\n");
        return 1;
    }
}

void UnityConcludeTest(void) {
    if (Unity.CurrentTestIgnored) {
        Unity.TestIgnores++;
    } else if (Unity.CurrentTestFailed) {
        Unity.TestFailures++;
    } else {
        printf("PASS: %s\n", Unity.CurrentTestName ? Unity.CurrentTestName : "unknown");
    }
}

void UnityDefaultTestRun(void (*func)(void), const char *name, const int line_num) {
    Unity.CurrentTestName = name;
    Unity.CurrentTestLineNumber = (uint32_t)line_num;
    Unity.NumberOfTests++;
    Unity.CurrentTestFailed = 0;
    Unity.CurrentTestIgnored = 0;

    if (TEST_PROTECT()) {
        func();
    }
    UnityConcludeTest();
}

void UnityAssertEqualNumber(const int64_t expected,
                            const int64_t actual,
                            const char *msg,
                            const uint32_t lineNumber) {
    if (expected != actual) {
        printf("FAIL: %s:%u: %s: Expected %lld Was %lld\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName,
               (long long)expected, (long long)actual);
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityAssertEqualString(const char *expected,
                            const char *actual,
                            const char *msg,
                            const uint32_t lineNumber) {
    if (expected == NULL && actual == NULL) return;
    if (expected == NULL || actual == NULL || strcmp(expected, actual) != 0) {
        printf("FAIL: %s:%u: %s: Expected '%s' Was '%s'\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName,
               expected ? expected : "NULL", actual ? actual : "NULL");
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityAssertEqualPointer(const void *expected,
                             const void *actual,
                             const char *msg,
                             const uint32_t lineNumber) {
    if (expected != actual) {
        printf("FAIL: %s:%u: %s: Expected %p Was %p\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName,
               expected, actual);
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityAssertTrue(const int condition,
                     const char *msg,
                     const uint32_t lineNumber) {
    if (!condition) {
        printf("FAIL: %s:%u: %s: Expected TRUE Was FALSE\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName);
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityAssertFalse(const int condition,
                      const char *msg,
                      const uint32_t lineNumber) {
    if (condition) {
        printf("FAIL: %s:%u: %s: Expected FALSE Was TRUE\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName);
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityAssertNull(const void *pointer,
                     const char *msg,
                     const uint32_t lineNumber) {
    if (pointer != NULL) {
        printf("FAIL: %s:%u: %s: Expected NULL Was %p\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName, pointer);
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityAssertNotNull(const void *pointer,
                        const char *msg,
                        const uint32_t lineNumber) {
    if (pointer == NULL) {
        printf("FAIL: %s:%u: %s: Expected NOT NULL\n",
               Unity.TestFile, lineNumber, msg ? msg : Unity.CurrentTestName);
        Unity.CurrentTestFailed = 1;
        TEST_ABORT();
    }
}

void UnityFail(const char *msg, const uint32_t lineNumber) {
    printf("FAIL: %s:%u: %s\n",
           Unity.TestFile, lineNumber, msg ? msg : "Test failed");
    Unity.CurrentTestFailed = 1;
    TEST_ABORT();
}
