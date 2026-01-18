#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "huffman.h"

// Compress given max size allowed and return the number of bytes written.
// Return a negative value on a failure.
long long huffman_encode(char* srcPath, char* destPath, long long maxInputSizeBytes, long long maxOutputSizeBytes) {
	u8* inData = (u8*)calloc(maxInputSizeBytes, 1);
	u8* outData = (u8*)calloc(maxInputSizeBytes, 1);
	if (inData == NULL || outData == NULL) return ALLOCATION_FAIL;

	FILE* in = fopen(srcPath, "rb");
	
	if (in == NULL) return INPUT_FAIL;
	u64 inSize = fread(inData, 1, maxInputSizeBytes, in);
	fclose(in);

	u64 inPos = 0;
	u64 outBit = 64; // Save the first 8 bytes to store the number of bits.

	// Count the frequency of each character in inData.
	Node* nodes = (Node*)calloc(512, sizeof(Node));
	int numNodes = 256; // Index of first available node when creating internal nodes.
	for (u64 i = 0; i < inSize; i++) {
		nodes[inData[i]].frequency++;
	}

	// Insert the character nodes into a priority queue.
	Node* q[256] = { 0 };
	String qCode[256] = { 0 };
	int qTop = -1;
	for (int i = 0; i < 256; i++) {
		Node* curr = nodes + i;
		if (curr->frequency > 0) {
			curr->left = NULL;
			curr->right = NULL;
			curr->value = i;

			// Insert this node.
			bool added = 0;
			for (int i = qTop; i >= 0; i--) {
				if (q[i]->frequency > curr->frequency) {
					q[i + 1] = curr;
					added = 1;
					break;
				}
				q[i + 1] = q[i];
			}
			qTop++;
			if(!added) q[0] = curr;
		}
	}
	
	Node extra;
	extra.left = NULL;
	extra.right = NULL;
	extra.value = 0;
	extra.frequency = 0;
	while (qTop <= 0) {
		// Special case: If there are fewer than 2 distinct characters, store an extra node up to twice.
		q[++qTop] = &extra;
	}

	// Combine and queue the nodes until we have one node.
	while (qTop > 0) {
		Node* a = q[qTop--];
		Node* b = q[qTop--];

		// Make a new internal node with children a and b.
		Node* curr = nodes + numNodes;
		numNodes++;
		curr->left = a;
		curr->right = b;
		curr->value = 0;
		curr->frequency = a->frequency + b->frequency;

		// Insert this node.
		bool added = 0;
		for (int i = qTop; i >= 0; i--) {
			if (q[i]->frequency > curr->frequency) {
				q[i + 1] = curr;
				added = 1;
				break;
			}
			q[i + 1] = q[i];
		}
		qTop++;
		if (!added) q[0] = curr;
	}

	Node* treeRoot = q[0];
	String code[256] = { 0 }; // 256 codes (binary strings), each with maximum possible length 256.

	// Traverse the tree to get the codes for all characters in the file.
	// Encode the codes, reusing q and qTop to make a node stack.
	while (qTop > -1) {
		String currCode = qCode[qTop];
		Node* curr = q[qTop--];

		// Write a 0 or 1 to indicate an internal or leaf node.
		if (curr->left == NULL && curr->right == NULL) {
			outData[outBit / 8] |= (u8)(1 << (outBit % 8));
			outBit++;

			// Indicate the value with eight bits.
			u8 x = curr->value;
			for (int i = 0; i < 8; i++) {
				outData[outBit / 8] |= (u8)((x & 1) << (outBit % 8)); // Write in order (low power to high power) from last bit to first bit of the value.
				x >>= 1;
				outBit++;
			}

			// Store the code we just finished creating.
			code[curr->value] = currCode;
		}
		else {
			// Bit is already 0, so just move past it.
			outBit++;

			q[++qTop] = curr->left;

			// Create the left node code in the queue.
			String* leftNodeCode = qCode + qTop;
			*leftNodeCode = currCode;
			int l = leftNodeCode->length;
			leftNodeCode->length = l + 1;
			leftNodeCode->data[l / 64] |= 0ull << (l % 64);

			q[++qTop] = curr->right;

			// Create the right node code in the queue.
			String* rightNodeCode = qCode + qTop;
			*rightNodeCode = currCode;
			l = rightNodeCode->length;
			rightNodeCode->length = l + 1;
			rightNodeCode->data[l / 64] |= 1ull << (l % 64);
		}
	}

	// Encode the file data.
	while (inPos < inSize) {
		u8 byte = inData[inPos++];
		int l = (code + byte)->length;

		// Write this code bit by bit.
		for (int i = 0; i < l; i++) {
			u8 codeBit = (((code + byte)->data[i / 64]) >> (i % 64)) & 1;
			outData[outBit / 8] |= codeBit << (outBit % 8); // Write a bit in order (low power to high power).
			outBit++;
		}
	}
	// Store the number of bits in the first 8 bytes.
	((u64*)outData)[0] = outBit;

	FILE* out = fopen(destPath, "wb");
	if (out == NULL) return OUTPUT_FAIL;
	u64 outNumBytes = (outBit + 7ull) / 8ull;
	fwrite(outData, 1, outNumBytes, out);
	fclose(out);

	free(inData);
	free(outData);
	free(nodes);
	return outBit / 8ull;
}

// Uncompress given max size allowed and return the number of bytes written.
// Return a negative value on a failure.
long long huffman_decode(char* srcPath, char* destPath, long long maxInputSizeBytes, long long maxOutputSizeBytes) {
	u8* inData = (u8*)calloc(maxInputSizeBytes, 1);
	u8* outData = (u8*)calloc(maxInputSizeBytes, 1);
	if (inData == NULL || outData == NULL) return ALLOCATION_FAIL;
	
	FILE* in = fopen(srcPath, "rb");
	if (in == NULL) return INPUT_FAIL;
	u64 inSize = fread(inData, 1, maxInputSizeBytes, in);
	fclose(in);

	u64 inNumBits = ((u64*)inData)[0];

	u64 inBit = 64;
	u64 outPos = 0;

	// Decode the codes, making the code tree.
	Node* nodes = (Node*)calloc(512, sizeof(Node));
	int numNodes = 1; // Index of first available node when creating nodes.
	Node* q[256] = { 0 };
	int qTop = 0;
	q[0] = nodes;
	while (qTop >= 0) {
		Node* curr = q[qTop--];

		// Read a 0 or 1 to indicate an internal or leaf node.
		char bit = (inData[inBit / 8] >> (inBit % 8)) & 1;
		inBit++;
		if (bit) {
			// If curr should be a leaf node, assign its value.
			u8 x = 0;
			for (int i = 0; i < 8; i++) {
				x |= ((inData[inBit / 8] >> (inBit % 8)) & 1) << i; // Read in order (low power to high power) from last bit to first bit of the value.
				inBit++;
			}
			curr->value = x;
		}
		else {
			// If curr should be an internal node, make two nodes and push them to the stack.
			curr->left = nodes + numNodes;
			numNodes++;
			curr->right = nodes + numNodes;
			numNodes++;
			q[++qTop] = curr->left;
			q[++qTop] = curr->right;
		}
	}

	// Decode the file data.
	while (inBit < inNumBits) {
		Node* curr = nodes;

		// Decode this encoded sequence of bits.
		while (1) {

			// If we have reached a leaf node, output its value.
			if (curr->left == NULL && curr->right == NULL) {
				outData[outPos++] = curr->value;
				break;
			}

			char codeBit = (inData[inBit / 8] >> (inBit % 8)) & 1; // Read a bit in order (low power to high power).
			inBit++;

			if (codeBit) {
				curr = curr->right;
			}else{
				curr = curr->left;
			}
		}
	}

	FILE* out = fopen(destPath, "wb");
	if (out == NULL) return OUTPUT_FAIL;
	fwrite(outData, 1, outPos, out);
	fclose(out);

	free(inData);
	free(outData);
	free(nodes);
	return outPos;
}

int main(int argc, char** argv) {

	if (argc == 5) {
		long long maxSizeBytes = 0;
		for (int i = 0; argv[4][i] != '\0'; i++) {
			if (argv[4][i] >= '0' && argv[4][i] < '9') {
				maxSizeBytes *= 10;
				maxSizeBytes += argv[4][i] - '0';
			}
		}

		long long success = 0;
		if (argv[1][0] == 'd') {
			printf("Decoding...\n");
			success = huffman_decode(argv[2], argv[3], maxSizeBytes, maxSizeBytes);
		}else{
			printf("Encoding...\n");
			success = huffman_encode(argv[2], argv[3], maxSizeBytes, maxSizeBytes);
		}

		if (success >= 0) {
			printf("Successfully wrote %lli bytes.\n", success);
		}else if(success == ALLOCATION_FAIL){
			printf("Failed to allocate %lli bytes to perform the task.\n", maxSizeBytes);
		}else if(success == INPUT_FAIL){
			printf("Failed to open input file %s.\n", argv[2]);
		}else if(success == OUTPUT_FAIL){
			printf("Failed to open output file %s.\n", argv[3]);
		}
	}else{
		printf("Need the following syntax: huffman encode/decode input.txt output.txt maxSizeInBytes\n");
	}

	return 0;
}