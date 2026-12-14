// The Win32 objects that connect a client and its host: anonymous pipes, events, shared memory and process handles,
// behind plain pointers so that no Windows header leaks out. Used by client.cpp and the host program only.
#pragma once
#include <cstddef>
#include <string>

namespace edifon::engine::ipc {

typedef void* Handle;

void closeHandle(Handle* h);

// An anonymous pipe. The end that a child is to get is made inheritable; the other is not.
bool createPipe(Handle* readEnd, Handle* writeEnd, bool inheritRead, bool inheritWrite, std::string* error);
bool writeAll(Handle h, const void* data, std::size_t size);
bool readAll(Handle h, void* data, std::size_t size);
// Bytes waiting in a pipe, or -1 when the other end is gone.
long pipeAvailable(Handle h);

Handle createEvent(bool inheritable, bool manualReset);
void setEvent(Handle h);
// Waits for one of the handles. The index of the one that is signalled, -1 when the time ran out, -2 on an error.
int waitAny(const Handle* handles, int count, unsigned timeoutMs);

// Shared memory. name may be empty for an unnamed block (handed down by inheritance).
Handle createMapping(std::size_t size, bool inheritable, const std::string& name, std::string* error);
Handle openMapping(const std::string& name);
void* mapView(Handle mapping, std::size_t size);
void unmapView(void* view);

// A handle to this process that a child inherits, so the child can notice when its parent is gone.
Handle inheritableSelf();
void makeNotInheritable(Handle h);

// Handles travel on the command line as decimal numbers.
std::string handleText(Handle h);
Handle handleFromText(const std::string& text);

// A name for a shared memory block that no other process uses at the same time.
std::string uniqueName(const char* what);

}  // namespace edifon::engine::ipc
