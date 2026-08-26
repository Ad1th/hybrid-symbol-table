#ifndef UNITY_FRAMEWORK_H
#define UNITY_FRAMEWORK_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *TestFile;
    const char *CurrentTestName;
    uint32_t CurrentTestLineNumber;
    uint32_t NumberOfTests;
    uint32_t TestFailures;
    uint32_t TestIgnores;
    uint32_t CurrentTestFailed;
    uint32_t CurrentTestIgnored;
    jmp_buf AbortFrame;
} UnityStorage_t;

extern UnityStorage_t Unity;

void UnityBegin(const char *filename);
int UnityEnd(void);
void UnityConcludeTest(void);
void UnityDefaultTestRun(void (*func)(void), const char *name, const int line_num);

void UnityAssertEqualNumber(const int64_t expected,
                            const int64_t actual,
                            const char *msg,
                            const uint32_t lineNumber);

void UnityAssertEqualString(const char *expected,
                            const char *actual,
                            const char *msg,
                            const uint32_t lineNumber);

void UnityAssertEqualPointer(const void *expected,
                             const void *actual,
                             const char *msg,
                             const uint32_t lineNumber);

void UnityAssertTrue(const int condition,
                     const char *msg,
                     const uint32_t lineNumber);

void UnityAssertFalse(const int condition,
                      const char *msg,
                      const uint32_t lineNumber);

void UnityAssertNull(const void *pointer,
                     const char *msg,
                     const uint32_t lineNumber);

void UnityAssertNotNull(const void *pointer,
                        const char *msg,
                        const uint32_t lineNumber);

void UnityFail(const char *msg, const uint32_t lineNumber);

#define TEST_PROTECT() (setjmp(Unity.AbortFrame) == 0)
#define TEST_ABORT() longjmp(Unity.AbortFrame, 1)

#define RUN_TEST(func) UnityDefaultTestRun(func, #func, __LINE__)

#define TEST_ASSERT(condition) UnityAssertTrue((condition), #condition, __LINE__)
#define TEST_ASSERT_TRUE(condition) UnityAssertTrue((condition), #condition, __LINE__)
#define TEST_ASSERT_FALSE(condition) UnityAssertFalse((condition), #condition, __LINE__)
#define TEST_ASSERT_NULL(pointer) UnityAssertNull((const void*)(pointer), #pointer, __LINE__)
#define TEST_ASSERT_NOT_NULL(pointer) UnityAssertNotNull((const void*)(pointer), #pointer, __LINE__)
#define TEST_ASSERT_EQUAL_INT(expected, actual) UnityAssertEqualNumber((int64_t)(expected), (int64_t)(actual), #actual, __LINE__)
#define TEST_ASSERT_EQUAL_UINT(expected, actual) UnityAssertEqualNumber((int64_t)(expected), (int64_t)(actual), #actual, __LINE__)
#define TEST_ASSERT_EQUAL_UINT32(expected, actual) UnityAssertEqualNumber((int64_t)(expected), (int64_t)(actual), #actual, __LINE__)
#define TEST_ASSERT_EQUAL_UINT64(expected, actual) UnityAssertEqualNumber((int64_t)(expected), (int64_t)(actual), #actual, __LINE__)
#define TEST_ASSERT_EQUAL_PTR(expected, actual) UnityAssertEqualPointer((const void*)(expected), (const void*)(actual), #actual, __LINE__)
#define TEST_ASSERT_EQUAL_STRING(expected, actual) UnityAssertEqualString((expected), (actual), #actual, __LINE__)
#define TEST_FAIL_MESSAGE(msg) UnityFail((msg), __LINE__)

#ifdef __cplusplus
}
#endif

#endif /* UNITY_FRAMEWORK_H */
