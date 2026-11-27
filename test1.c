#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#define KIB4 0x1000

typedef int32_t I4;

typedef uint8_t U1;
typedef uint32_t U4;
typedef uint64_t U8;

typedef struct Str Str;

struct Str {
	U1 *start;
	U4 length;
};

I4 cmp_Str(Str x, Str y) {
	I4 dl = x.length - y.length;
	return dl ? dl : memcmp(x.start, y.start, x.length);
}

typedef struct FIFO FIFO;

struct FIFO {
	Str (*get_str)(void *ins);
	void (*consume)(void *ins, U4 count);
	Str (*reserve)(void *ins, U4 min);
	void (*commit)(void *ins, U4 count);
};

typedef struct MF4 MF4;

struct MF4 {
	U1 *buffer;
	U4 start;
	U4 end;
};

Str get_str_MF4(void *ins) {
	MF4 *mf = ins;
	return (Str){.start = mf->buffer + mf->start, mf->end - mf->start};
}

void consume_MF4(void *ins, U4 count) {
	MF4 *mf = ins;
	assert(mf->end - mf->start >= count);
	mf->start += count;
	if (mf->start < KIB4) return;
	mf->start -= KIB4;
	mf->end -= KIB4;
}

Str reserve_MF4(void *ins, U4 min) {
	MF4 *mf = ins;
	U4 space = KIB4 - (mf->end - mf->start);
	assert(space >= min);
	return (Str){.start = mf->buffer + mf->end, space};
}

void commit_MF4(void *ins, U4 count) {
	MF4 *mf = ins;
	mf->end += count;
	assert(mf->end - mf->start <= KIB4);
}

FIFO fifo_mf4 = {
	.get_str = &get_str_MF4,
	.consume = &consume_MF4,
	.reserve = &reserve_MF4,
	.commit = &commit_MF4
};

typedef struct Source Source;

struct Source {
  	U4 (*read)(void *ins, Str into);
};

U4 read_file(void *ins, Str into) {
	U4 _read = read((U8)ins, into.start, into.length);
	assert(_read != -1);
	return _read;
}

Source source_file = {.read = &read_file};

U4 pull(U4 min, FIFO *fifo, void *ins_fifo, Source *source, void *ins_source) {
	U4 _read = source->read(ins_source, fifo->reserve(ins_fifo, min));
	fifo->commit(ins_fifo, _read);
	return _read;
}
