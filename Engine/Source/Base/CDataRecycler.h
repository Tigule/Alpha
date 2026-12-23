#pragma once

#include <storm.h>

#include <new.h>

template <class T>
class TExtraInstanceRecycler;

template <class T>
class TExtraInstanceRecyclable {
  friend class TExtraInstanceRecycler<T>;

 protected:
  void SetRecycleBytes(DWORD recycleBytes) {
    m_recycleBytes = recycleBytes;
  }

  DWORD GetRecycleBytes() const {
    return m_recycleBytes;
  }

 private:
  DWORD m_recycleBytes;
};

class CDataRecycler {
 public:
  enum {
    eDefaultNodesPerBlock = 16
  };

  enum {
    eDefaultMaxNodes = 0x7FFFFFFF
  };

  CDataRecycler(UINT nodesPerBlock = eDefaultNodesPerBlock, LONG maxNodes = eDefaultMaxNodes);
  CDataRecycler(const CDataRecycler &);
  virtual ~CDataRecycler();

  virtual void Clear();

  void GetData(LPVOID &data, DWORD &bytes, LPCSTR fileName, int lineNumber);
  void PutData(LPVOID data, DWORD bytes, LPCSTR fileName, int lineNumber);
  void GetAndResizeData(DWORD allocBytes, LPVOID &data, DWORD &bytes, LPCSTR fileName, int lineNumber) {
    GetData(data, bytes, fileName, lineNumber);
    if (bytes < allocBytes) {
      data = ReallocData(data, allocBytes, &bytes, fileName, lineNumber);
    }
  }

  virtual LPVOID AllocData(DWORD allocBytes, DWORD *bytes, LPCSTR fileName, int lineNumber);
  virtual LPVOID ReallocData(LPVOID data, DWORD allocBytes, DWORD *bytes, LPCSTR fileName, int lineNumber);
  virtual void   FreeData(LPVOID data, LPCSTR fileName, int lineNumber);

 private:
  CDataRecycler &operator=(const CDataRecycler &);

  struct Node {
    Node  *m_next;
    LPVOID m_data;
    DWORD  m_bytes;
  };

  struct NodeBlock {
    NodeBlock *m_next;
    Node       m_nodes[1];
  };

  void   Link(LPVOID *list, LPVOID item, int nextOffset);
  LPVOID Unlink(LPVOID *list, int nextOffset);

  void Link(Node **list, Node *node) {
    Link((LPVOID *)list, node, offsetof(Node, m_next));
  }

  Node *Unlink(Node **list) {
    return (Node *)Unlink((LPVOID *)list, offsetof(Node, m_next));
  }

  void Link(NodeBlock **list, NodeBlock *nodeBlock) {
    Link((LPVOID *)list, nodeBlock, offsetof(NodeBlock, m_next));
  }

  NodeBlock *Unlink(NodeBlock **list) {
    return (NodeBlock *)Unlink((LPVOID *)list, offsetof(NodeBlock, m_next));
  }

  void Link(Node **list, NodeBlock *nodeBlock);

  LONG       m_nodesRecyclable;
  UINT       m_nodesPerBlock;
  NodeBlock *m_nodeBlockList;
  Node      *m_nodeFullList;
  Node      *m_nodeEmptyList;
};

template <class T>
class TExtraInstanceRecycler : protected CDataRecycler {
 public:
  enum {
    eDefaultMaxBytesPerInstance = -1
  };

  TExtraInstanceRecycler(UINT nodesPerBlock = 0, LONG maxNodes = 0, DWORD maxBytesPerInstance = eDefaultMaxBytesPerInstance)
      : CDataRecycler(nodesPerBlock, maxNodes), m_maxBytesPerInstance(maxBytesPerInstance) {
  }

  virtual ~TExtraInstanceRecycler() {
  }

  virtual void Clear() {
    CDataRecycler::Clear();
  }

  T *Get(DWORD bytes) {
    DWORD  recycleBytes;
    LPVOID data;

    if (bytes <= m_maxBytesPerInstance) {
      GetAndResizeData(bytes, data, recycleBytes, typeid(T).INTERNALRAWNAME(), SERR_LINECODE_OBJECT);
    } else {
      data = AllocData(bytes, &recycleBytes, typeid(T).INTERNALRAWNAME(), SERR_LINECODE_OBJECT);
    }

    new (data) T;
    ((T *)data)->SetRecycleBytes(recycleBytes);
    return (T *)data;
  }

  void Put(T *instance) {
    DWORD recycleBytes = instance->GetRecycleBytes();

    instance->~T();
    if (recycleBytes <= m_maxBytesPerInstance) {
      PutData(instance, recycleBytes, typeid(T).INTERNALRAWNAME(), SERR_LINECODE_OBJECT);
    } else {
      FreeData(instance, typeid(T).INTERNALRAWNAME(), SERR_LINECODE_OBJECT);
    }
  }

 private:
  TExtraInstanceRecycler &operator=(const TExtraInstanceRecycler &);

  DWORD m_maxBytesPerInstance;
};
