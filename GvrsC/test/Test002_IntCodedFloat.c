// Test002_IntCodedFloat.c
// Verify the stored integer codes and decoded values after reopening a raster.

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <sys/stat.h>
#include "GvrsBuilder.h"

static void checkStatus(int status, const char* operation) {
	if (status) {
		fprintf(stderr, "%s failed with status %d\n", operation, status);
		exit(EXIT_FAILURE);
	}
}

// The first cell is copied through the public float API from an integer code.
// The rest include both exact grid points and values that must truncate.
static const struct {
	const char* name;
	float scale, offset;
	int32_t code, fill;
	float inputs[3];
	int32_t expected[3];
} cases[] = {
	{ "z", 4, 100, 5, INT32_MIN, { 99.5f, 100, NAN }, { -2, 0, INT32_MIN } },
	{ "positive", 5, 0.125f, 1, INT32_MIN, { 0.5f, 0.125f, 0 }, { 1, 0, 0 } },
	{ "negative", 5, -0.125f, -1, INT32_MIN, { -0.5f, -0.125f, 0 }, { -1, 0, 0 } },
	{ "fill", 5, 0.125f, 1, 1, { 0.625f, 0.75f, 1 }, { 2, 3, 4 } }
};

int main(int argc, char* argv[]) {
	struct stat info;
	if (argc != 2 || stat(argv[1], &info) == 0 || errno != ENOENT) {
		fprintf(stderr, "Usage: Test002_IntCodedFloat <new temporary file>\n");
		return EXIT_FAILURE;
	}
	const char* path = argv[1];
	GvrsBuilder* builder;
	GvrsElementSpec* spec;
	Gvrs* gvrs;
	checkStatus(GvrsBuilderInit(&builder, 2, 2), "Builder initialization");
	const int n = (int)(sizeof(cases) / sizeof(cases[0]));
	for (int k = 0; k < n; k++) {
		checkStatus(GvrsBuilderAddElementIntCodedFloat(builder, cases[k].name,
			cases[k].scale, cases[k].offset, &spec), "Add element");
		if (cases[k].fill != INT32_MIN) {
			checkStatus(GvrsElementSpecSetRangeInt(spec, 2, 4), "Set range");
			checkStatus(GvrsElementSpecSetFillValueInt(spec, cases[k].fill), "Set fill");
		}
	}
	checkStatus(GvrsBuilderOpenNewGvrs(builder, path, &gvrs), "Create raster");
	GvrsBuilderFree(builder);

	for (int k = 0; k < n; k++) {
		GvrsElement* e = GvrsGetElementByIndex(gvrs, k);
		float value;
		checkStatus(GvrsElementWriteInt(e, 0, 0, 2), "Initialize destination");
		checkStatus(GvrsElementWriteInt(e, 0, 1, cases[k].code), "Seed integer");
		checkStatus(GvrsElementReadFloat(e, 0, 1, &value), "Decode integer");
		checkStatus(GvrsElementWriteFloat(e, 0, 0, value), "Copy float");
		for (int i = 1; i < 4; i++) {
			checkStatus(GvrsElementWriteFloat(e, i / 2, i % 2, cases[k].inputs[i - 1]), "Write float");
		}
	}
	checkStatus(GvrsClose(gvrs), "Close raster");

	checkStatus(GvrsOpen(&gvrs, path, "r"), "Reopen raster");
	int failures = 0;
	for (int k = 0; k < n; k++) {
		GvrsElement* e = GvrsGetElementByIndex(gvrs, k);
		for (int i = 0; i < 4; i++) {
			int32_t code;
			float value;
			checkStatus(GvrsElementReadInt(e, i / 2, i % 2, &code), "Read integer");
			checkStatus(GvrsElementReadFloat(e, i / 2, i % 2, &value), "Read float");
			int32_t expected = i == 0 ? cases[k].code : cases[k].expected[i - 1];
			float decoded = expected / cases[k].scale + cases[k].offset;
			if (code != expected || (expected == INT32_MIN ? !isnan(value) : value != decoded)) {
				fprintf(stderr, "%s cell %d: expected code %d, got %d (%.9g)\n",
					cases[k].name, i, expected, code, value);
				failures++;
			}
		}
	}
	checkStatus(GvrsClose(gvrs), "Close raster");
	checkStatus(remove(path), "Remove temporary file");
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
