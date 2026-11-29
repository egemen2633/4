#include "test1.c"
#include <stdbool.h>

typedef struct Iter Iter;

struct Iter {
	U1 *end;
	I4 i;
};

Iter create_Iter(Str str) {
	return (Iter){
		.end = str.start + str.length,
		.i = -str.length
	};
}

bool next_Iter(Iter *it, U1 *out) {
	if (!it->i) return false;
	*out = it->end[it->i++];
	if (*out != '\\') return true;
	if (!it->i) {
		it->i--;
		return false;
	}
	*out = it->end[it->i++];
	if (*out == '\\') return true;
	if (!it->i) {
		it->i -= 2;
		return false;
	}
	*out = from_hex(*out) | (from_hex(it->end[it->i++]) << 4);
	return true;
}

typedef struct Token Token;
typedef void PrintToken(Token *);
typedef void MatchLexer(Str, Token *);
typedef struct RuleLexer RuleLexer;

#define NONE_TAG_TOKEN 0
#define EOF_TAG_TOKEN 1
#define CHAR_TAG_TOKEN 3
#define STR_TAG_TOKEN 4

struct Token {
	U4 tag;
	U4 read;
	union {
		Str str;
		U1 c;
	} data;
};

struct RuleLexer {
	SL link;
	MatchLexer *match;
};

void match_char(Str str, Token *t) {
	Iter it = create_Iter(str);
	t->tag = EOF_TAG_TOKEN; t->read = 0;
	if (!next_Iter(&it, &t->data.c)) return;
	t->tag = CHAR_TAG_TOKEN; t->read = it.i + str.length;
}

void match_space(Str str, Token *t) {
	Iter it = create_Iter(str);
	U1 c;
	U4 last;
	do
		last = it.i;
	while (next_Iter(&it, &c) && is_space(c));
	t->tag = NONE_TAG_TOKEN;
	t->read = str.length + last;
}

void match_str(Str str, Token *t) {}


void match_lexer(RuleLexer *first, Token *t,
		FIFO *fifo, void *ins_fifo, Source *source, void *ins_source) {
	RuleLexer *rule = first;
loop:
	rule->match(fifo->get_str(ins_fifo), t);
	fifo->consume(ins_fifo, t->read);
	rule = container_of(rule->link.next, RuleLexer, link);
	switch (t->tag) {
	case EOF_TAG_TOKEN:
		if (!pull(0, fifo, ins_fifo, source, ins_source)) return;
		rule = first;
		goto loop;
	case NONE_TAG_TOKEN:
		if (t->read) rule = first;
		goto loop;
	default:
		return;
	}
}
