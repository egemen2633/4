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
typedef Token MatchLexer(Str str);
typedef struct RuleLexer RuleLexer;

#define NULL_TAG_TOKEN 0
#define CHAR_TAG_TOKEN 1
#define STR_TAG_TOKEN 2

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

Token match_char(Str str) {
	Iter it = create_Iter(str);
	Token t;
	t.tag = NULL_TAG_TOKEN;
	t.read = 0;
	if (!next_Iter(&it, &t.data.c)) return t;
	t.tag = CHAR_TAG_TOKEN;
	t.read = it.i + str.length;
	return t;
}

