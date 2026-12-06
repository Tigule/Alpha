#pragma once

#include "cdyntable.h"

namespace NTempest {

  enum {
    eMinPValue = 16
  };

  enum {
    eMaxPValue = 0x7FFFFFEE
  };

  enum {
    eDefPValue = 0x3FFFFFFF
  };

  enum {
    eLowSystemPValue = 0
  };

  enum {
    eHighSystemPValue = 0x7FFFFFFF
  };

  template <class T, class B>
  class CPriorityQ : public CDynTable<T> {
   public:
    using CDynTable<T>::Grow;
    using CDynTable<T>::Used;

    enum {
      eRootIndex = 1
    };

    CPriorityQ(const CDynParms &dp = CDynParms()) : CDynTable<T>(dp, 0, 0, 0) {
      if (!this->IsValid()) {
#line 177
        SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, "\"CPriorityQ<T, B>: construction of base class failed.\"", FALSE);
#line 40
      }

#ifdef ASSERTIONS_ENABLED
#line 178
      ASSERT(Grow());
#line 44
#else
      Grow();
#endif
    }
    CPriorityQ(const CPriorityQ &other) : CDynTable<T>(other) {
    }

    virtual ~CPriorityQ() {
    }

    void Validate() const;

    bool HasEntries() const {
#line 159
      ASSERT(Used() > 0);
#line 58
      return Used() > eRootIndex;
    }

    DWORD EntriesInQueue() const {
      ASSERT(Used() > 0);
      return Used() - eRootIndex;
    }
    T Root() const {
      return (*this)[eRootIndex];
    }

    void Enqueue(T value) {
      Grow();

      DWORD entry = Used() - 1;
      while (entry > eRootIndex) {
        DWORD parent = entry >> 1;
        if (!B::HasHigherPriority(value, (*this)[parent])) {
          break;
        }

        (*this)[entry] = (*this)[parent];
        entry >>= 1;
      }

      (*this)[entry] = value;
    }

    T Dequeue() {
      T root = Root();
      T k = (*this)[Used() - 1];

      this->RemoveLast();

      if (Used() < 2) return root;

      DWORD entry = eRootIndex;
      DWORD hbound = Used() - 1;
      DWORD lbound = hbound >> 1;

      while (entry <= lbound) {
        DWORD child = entry << 1;

        if (child < hbound && B::HasHigherPriority((*this)[child + 1], (*this)[child]))
          ++child;

        if (B::HasHigherPriority(k, (*this)[child]))
          break;
        (*this)[entry] = (*this)[child];
        entry = child;
      }

      (*this)[entry] = k;
      return root;
    }

    void DiscardAll() {
      if (Used() > eRootIndex) {
        CDynTable<T>::Remove(eRootIndex, Used() - eRootIndex);
      }
    }
  };

}  // namespace NTempest
