/* Error message table (see
 * docs/memory.md). Byte-exact public error strings for
 * GrannyExplainErrorCode. */
static const char *const kGrannyErrorStrings[20] = {
  "GrannyOK: No errors",
  "GrannyUnknownError: The error state is indeterminate",
  "GrannyOutOfHandles: No handle values left for an Open operation",
  "GrannyOutOfMemory: No memory left for an operation",
  "GrannyInvalidCall: A function was called at an illegal time",
  "GrannyInvalidPointer: A bad pointer was encountered",
  "GrannyInvalidHandle: A bad handle was encountered",
  "GrannyInvalidIndex: An out-of-range index was encountered",
  "GrannyInvalidFlags: An illegal flag was encountered",
  "GrannyInvalidString: An illegal string was encountered",
  "GrannyMismatchedHandles: Handles that should have matched didn't",
  "GrannyMismatchedVersions: The .h file used doesn't match the .dll",
  "GrannyNoTextureFormats: No texture formats were allowed",
  "GrannyUnableToReadFromFile: A required file could not be read from",
  "GrannyUnableToParseFile: A required file had bad data",
  "GrannyUnableToFindData: A required file was missing requested data",
  "GrannyUnableToWriteToFile: A required file could not be written to",
  "GrannyOperationNotSupported: An internal operation is not supported",
  "GrannyOperationFailure: An internal operation failed unexpectedly",
  "GrannyEntered: A diagnostic API-entrance message",
};
