/**
 * @file result_context.h
 * @brief Global result/error state for API exports.
 *
 * Every export writes its result through this context. SetResult
 * updates LastResult always, and additionally increments ErrorCount
 * and sets LastError when the result is not the OK value.
 */
#ifndef GRANNY_RUNTIME_RESULT_CONTEXT_H
#define GRANNY_RUNTIME_RESULT_CONTEXT_H

#include <granny/internal/layouts.h>

namespace granny {

/**
 * @brief Returns the process-global result context.
 * @return Reference to the singleton result context.
 */
granny_result_context &ResultContext();

/**
 * @brief Pushes a function name onto the call stack (increments depth).
 * @param function_name Name of the entering function (for diagnostics).
 */
void ResultContextPush(const char *function_name);

/**
 * @brief Sets the result in the global context.
 * @param result Result code to store.
 * @return The result code that was set (pass-through).
 */
int ResultContextSetResult(int result);

} // namespace granny

#endif /* GRANNY_RUNTIME_RESULT_CONTEXT_H */
