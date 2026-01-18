#pragma once

#define ALLOCATION_FAIL -1
#define INPUT_FAIL -2
#define OUTPUT_FAIL -3

typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;

typedef struct Node {
	int frequency;
	u8 value;
	struct Node* left;
	struct Node* right;
} Node;

typedef struct String {
	int length;
	u64 data[8];
} String;

long long huffman_encode(char* srcPath, char* destPath, long long maxInputSizeBytes, long long maxOutputSizeBytes);

long long huffman_decode(char* srcPath, char* destPath, long long maxInputSizeBytes, long long maxOutputSizeBytes);