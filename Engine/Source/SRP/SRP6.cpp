#include "SRP6.h"
#include "SHA.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef void *BigInteger;

SRP6_Random::SRP6_Random(unsigned int seed) {
  struct {
    time_t       ltime;
    unsigned int msec;
    int          random;
  } preseed;
  SHA1_CONTEXT context;

  time(&preseed.ltime);
  preseed.msec = seed;
  srand(seed);
  preseed.random = rand();

  SHA1_Init(&context);
  SHA1_Update(&context, (unsigned char *)&preseed, sizeof(preseed));
  SHA1_Final(this->m_randkey1, &context);

  memcpy(this->m_randkey2, this->m_randkey1, sizeof(this->m_randkey2));
  memset(this->m_randpool, 0, sizeof(this->m_randpool));
  this->m_inpool = 0;
}

void SRP6_Random::GenerateRandomBytes(unsigned char *data, unsigned int size) {
  SHA1_CONTEXT context;

  if (!size) {
    return;
  }

  while (size > this->m_inpool) {
    memcpy(data, &this->m_randpool[sizeof(this->m_randpool) - this->m_inpool], this->m_inpool);
    data += this->m_inpool;
    size -= this->m_inpool;

    SHA1_Init(&context);
    SHA1_Update(&context, this->m_randkey1, sizeof(this->m_randkey1));
    SHA1_Update(&context, this->m_randpool, sizeof(this->m_randpool));
    SHA1_Update(&context, this->m_randkey2, sizeof(this->m_randkey2));
    SHA1_Final(this->m_randpool, &context);

    this->m_inpool = sizeof(this->m_randpool);
  }

  if (size > 0) {
    memcpy(data, &this->m_randpool[sizeof(this->m_randpool) - this->m_inpool], size);
    this->m_inpool -= size;
  }
}
