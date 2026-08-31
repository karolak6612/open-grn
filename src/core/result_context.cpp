/**
 * @file result_context.cpp
 * @brief Global result/error state implementation.
 *
 * The global is zero-initialized, matching the standard's zero-filled .data
 * state: OkValue=0, LastResult=0, LastError=0, CallDepth=0, ErrorCount=0,
 * TraceEnabled=0, ErrorTable=0, TraceFile=0.
 */
#include "result_context.h"

namespace granny {

namespace {
granny_result_context g_result_context;
} // namespace

/** @brief Returns the process-global result context.
 *  @return Reference to the singleton result context.
 */
granny_result_context &ResultContext() { return g_result_context; }

/** @brief Pushes a function name onto the call stack (increments depth).
 *  @param function_name Name of the entering function (for diagnostics).
 */
void ResultContextPush(const char *function_name) {
  (void)function_name;
  g_result_context.CallDepth += 1;
}

/** @brief Sets the result in the global context.
 *
 *  Updates LastResult always. When the result differs from OkValue,
 *  increments ErrorCount and stores the code in LastError.
 *
 *  @param result Result code to store.
 *  @return The result code that was set (pass-through).
 */
/** @brief Sets the result in the global context.
 *  @param result Result code to store.
 *  @return The result code that was set (pass-through).
 */
int ResultContextSetResult(int result) {
  granny_result_context &ctx = g_result_context;
  ctx.LastResult = static_cast<uint32_t>(result);
  if (result != static_cast<int>(ctx.OkValue)) {
    ctx.ErrorCount += 1;
    ctx.LastError = static_cast<uint32_t>(result);
  }
  return result;
}

} // namespace granny
