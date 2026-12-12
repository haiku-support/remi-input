/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_COMMON_BOUNDED_QUEUE_H
#define HAIKURIME_COMMON_BOUNDED_QUEUE_H


#include <cstddef>
#include <vector>


namespace haikurime {


/*! Fixed capacity FIFO. Not thread safe; callers must serialize access
	(e.g. by confining the queue to one looper).
*/
template<typename T>
class BoundedQueue {
public:
	explicit BoundedQueue(size_t capacity)
		:
		fItems(capacity),
		fCapacity(capacity),
		fHead(0),
		fCount(0)
	{
	}

	size_t Capacity() const { return fCapacity; }
	size_t Size() const { return fCount; }
	bool IsEmpty() const { return fCount == 0; }
	bool IsFull() const { return fCount == fCapacity; }

	bool Push(const T& item)
	{
		if (fCapacity == 0 || fCount == fCapacity)
			return false;
		fItems[(fHead + fCount) % fCapacity] = item;
		fCount++;
		return true;
	}

	/*! Pushes an item, replacing the oldest one when full. Only suitable
		for coalescable state such as candidate window snapshots; not for
		commits or ordered key results.
	*/
	bool PushReplacingOldest(const T& item)
	{
		if (fCapacity == 0)
			return false;
		if (fCount < fCapacity) {
			fItems[(fHead + fCount) % fCapacity] = item;
			fCount++;
			return true;
		}
		fItems[fHead] = item;
		fHead = (fHead + 1) % fCapacity;
		return true;
	}

	bool Pop(T& item)
	{
		if (fCount == 0)
			return false;
		item = fItems[fHead];
		fHead = (fHead + 1) % fCapacity;
		fCount--;
		return true;
	}

	bool Peek(T& item) const
	{
		if (fCount == 0)
			return false;
		item = fItems[fHead];
		return true;
	}

	void Clear()
	{
		fHead = 0;
		fCount = 0;
	}

private:
	std::vector<T>	fItems;
	size_t			fCapacity;
	size_t			fHead;
	size_t			fCount;
};


/*! Single slot that always holds the newest value and reports whether it
	has been consumed. Used to coalesce candidate window refreshes so that
	slow painting cannot build an unbounded backlog.
*/
template<typename T>
class LatestValue {
public:
	LatestValue()
		:
		fHasValue(false)
	{
	}

	void Set(const T& value)
	{
		fValue = value;
		fHasValue = true;
	}

	bool Take(T& value)
	{
		if (!fHasValue)
			return false;
		value = fValue;
		fHasValue = false;
		return true;
	}

	bool HasValue() const { return fHasValue; }
	void Clear() { fHasValue = false; }

private:
	T		fValue;
	bool	fHasValue;
};


} // namespace haikurime


#endif // HAIKURIME_COMMON_BOUNDED_QUEUE_H
