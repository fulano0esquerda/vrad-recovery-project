#ifndef THREADTOOLS_H
#define THREADTOOLS_H

#ifndef _WIN32
#include <pthread.h>
#else
#include <intrin.h>

class CInterlockedInt
{
public:
	CInterlockedInt() : m_val(0) {}
	CInterlockedInt(int val) : m_val(val) {}
	operator int() const { return m_val; }
	bool AssignIf(int oldVal, int newVal)
	{
		return _InterlockedCompareExchange((long*)&m_val, newVal, oldVal) == oldVal;
	}
private:
	volatile int m_val;
};

inline void ThreadPause() { _mm_pause(); }

#endif

#define ThreadSleep( ms ) Sleep( ms )

#endif // THREADTOOLS_H
