#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

#define KIB4 0x1000
#define container_of(x, T, m) ((T *)((U1 *)(x) - offsetof(T, m)))

typedef int32_t I4;

typedef uint8_t U1;
typedef uint32_t U4;
typedef uint64_t U8;


bool is_digit(U1 c) { return c - '0' < 10u; }
bool is_lower(U1 c) { return c - 'a' < 26u; }
bool is_upper(U1 c) { return c - 'A' < 26u; }
U1 to_lower(U1 c) { return c | 32; }
U1 to_upper(U1 c) { return c & ~32; }
bool is_alpha(U1 c) { return is_upper(to_upper(c)); }
bool is_alnum(U1 c) { return is_alpha(c) || is_digit(c); }
bool is_space(U1 c) { return c == ' ' || c == '\t' || c == '\n'; }
bool is_printable(U1 c) { return c - ' ' < 95u; }

U1 to_HEX(U1 c) {
	static U1 chars[16] = "0123456789ABCDEF";
	assert(!(c & 0xF0));
	return chars[c];
}

U1 from_hex(U1 c) {
	c -= '0';
	if (c < 10) return c;
	c -= 'A' - '0';
	c &= ~32;
	if (c < 6) return c + 10;
	abort();
}

void print_char1(U1 c) {
	if (is_printable(c)) {
		if (c == '\\')
			putchar('\\');
		putchar(c);
		return;
	}

	fwrite((U1[3]){
		'\\', to_HEX(c & 0xF), to_HEX(c >> 4)
	}, 1, 3, stdout);
}

void print_char2(U1 c) {
	if (is_alnum(c) || c == '_') {
		putchar(c);
		return;
	}

	putchar('~');
	print_char1(c);
}


#define cStr(x) ((Str){.start = (U1 *)x, .length = sizeof(x) - 1})

typedef struct Str Str;

struct Str {
	U1 *start;
	U4 length;
};

I4 cmp_Str(Str x, Str y) {
	I4 dl = x.length - y.length;
	return dl ? dl : memcmp(x.start, y.start, x.length);
}

void print_Str(Str x, void (*print_char)(U1)) {
	U1 *ptr = x.start + x.length;
	for (I4 i = -x.length; i; i++)
		print_char(ptr[i]);
}


typedef struct FIFO FIFO;

typedef void consume_FIFO(void *ins, U4 count);

struct FIFO {
	Str (*get_str)(void *ins);
	consume_FIFO *consume;
	Str (*reserve)(void *ins, U4 min);
	void (*commit)(void *ins, U4 count);
};


typedef struct MF4 MF4;

struct MF4 {
	U1 *buffer;
	U4 start;
	U4 end;
};

void alloc_MF4(MF4 *mf) {
	int fd = memfd_create("", 0);
	assert(fd != -1);
	assert(ftruncate(fd, KIB4) != -1);
	assert((mf->buffer = mmap(NULL, KIB4 * 2, PROT_NONE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)) != MAP_FAILED);
	assert(mmap(mf->buffer, KIB4, PROT_READ | PROT_WRITE,
		MAP_SHARED | MAP_FIXED, fd, 0) != MAP_FAILED);
	assert(mmap(mf->buffer + KIB4, KIB4, PROT_READ | PROT_WRITE,
		MAP_SHARED | MAP_FIXED, fd, 0) != MAP_FAILED);
	close(fd);
}

void free_MF4(MF4 *mf) {
	munmap(mf->buffer, KIB4 * 2);
}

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


typedef struct SL SL;

struct SL {
	SL *next;
};

SL *pop_next_SL(SL *prev) {
	SL *x = prev->next;
	prev->next = x->next;
	return x;
}

void insert_after_SL(SL *prev, SL *x) {
	x->next = prev->next;
	prev->next = x;
}


typedef struct DL DL;

struct DL {
	DL *next;
	DL *prev;
};

DL *pop_DL(DL *x) {
	x->prev->next = x->next;
	x->next->prev = x->prev;
	return x;
}

void insert_DL(DL *prev, DL *x, DL *next) {
	x->prev = prev;
	x->next = next;
	prev->next = x;
	next->prev = x;
}

void insert_after_DL(DL *prev, DL *x) {
	insert_DL(prev, x, prev->next);
}

void insert_before_DL(DL *next, DL *x) {
	insert_DL(next->prev, x, next);
}
