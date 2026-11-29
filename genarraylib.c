/*
 * genarraylib.c — chunked array whose elements can hold any primitive type
 *
 * Author: Mackenzie Nelson
 *
 * Each element is a tagged union: a type tag plus a union holding an int,
 * float, double, char, short, bool, or a short string. That lets one array
 * mix types, e.g. [4, 1.2, "hi", true].
 *
 * Elements are grouped into fixed-size chunks, and each slot is in one of
 * three states:
 *
 *   VOID   usable but not set yet
 *   ERROR  past the end of its chunk's capacity; never readable or writable
 *   typed  holds a value (INT, FLOAT, ... STRING)
 *
 *   chunk 0: [ 0  1  2  VOID VOID | ERROR ERROR ... ]   capacity 5
 *   chunk 1: [ ERROR ERROR ...                       ]   capacity 0
 *   chunk 2: [ 3  4  VOID         | ERROR ERROR ... ]   capacity 3
 *
 * Logical index i counts only the usable (non-ERROR) slots across chunks in
 * order, so above, index 3 lives in chunk 2, slot 0.
 *
 * The whole array is a plain struct with no heap memory, and every function
 * takes it by value. A setter therefore returns the updated copy along with
 * a success flag (generic_array_response_t) rather than modifying its input.
 */

#include "genarraylib.h"

/* ── Helpers ───────────────────────────────────────────────────────────── */

static int clamp(int value, int lo, int hi)
{
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

/*
 * Translates logical index `index` into a pointer to its slot, or NULL if
 * the index is out of range. Takes a pointer so the slot can be modified.
 */
static generic_element_t *locate(generic_array_t *genarr, int index)
{
    if (index < 0 || index >= genarr->total_elements) {
        return NULL;
    }

    for (int c = 0; c < genarr->chunk_capacity; c++) {
        generic_array_chunk_t *chunk = &genarr->chunks[c];
        if (index < chunk->element_capacity) {
            return &chunk->elements[index];
        }
        index -= chunk->element_capacity; /* skip this chunk's usable slots */
    }
    return NULL; /* unreachable while total_elements matches the chunks */
}

/*
 * Shared body of every set_element_* function: writes `value` into slot
 * `index` of a copy of the array. Fails, leaving the copy unchanged, if the
 * index is out of range or the slot is ERROR.
 */
static generic_array_response_t set_slot(generic_array_t genarr, int index, generic_element_t value)
{
    generic_array_response_t response = { .success = false };

    generic_element_t *slot = locate(&genarr, index);
    if (slot != NULL && slot->type != GENERIC_TYPE_ERROR) {
        *slot = value;
        response.success = true;
    }

    response.array = genarr;
    return response;
}

/* Starts a typed element with its value zeroed. */
static generic_element_t typed(generic_type_t type)
{
    generic_element_t element;
    memset(&element, 0, sizeof element);
    element.type = type;
    return element;
}

/* ── Construction ──────────────────────────────────────────────────────── */

generic_element_t create_generic_element(bool usable)
{
    return typed(usable ? GENERIC_TYPE_VOID : GENERIC_TYPE_ERROR);
}

/* The first `capacity` slots are VOID and the rest are ERROR. Capacity is
 * clamped to [0, MAX_ELEMENTS_PER_CHUNK]. */
generic_array_chunk_t create_generic_array_chunk(const int capacity)
{
    generic_array_chunk_t chunk;
    chunk.element_capacity = clamp(capacity, 0, MAX_ELEMENTS_PER_CHUNK);

    for (int i = 0; i < MAX_ELEMENTS_PER_CHUNK; i++) {
        chunk.elements[i] = create_generic_element(i < chunk.element_capacity);
    }
    return chunk;
}

/*
 * Builds chunk i with capacity per_chunk_capacities[i] for the first
 * chunk_capacity chunks (clamped to [0, MAX_CHUNKS]); the remaining chunks
 * have capacity 0. Then fills the first num_initial_elements usable slots
 * with the ints 0, 1, 2, ... (extra elements beyond the capacity are dropped).
 */
generic_array_t create_generic_array(const int chunk_capacity, const int per_chunk_capacities[],
                                     const int num_initial_elements)
{
    generic_array_t array;
    array.chunk_capacity = (per_chunk_capacities == NULL) ? 0 : clamp(chunk_capacity, 0, MAX_CHUNKS);
    array.total_elements = 0;

    for (int c = 0; c < MAX_CHUNKS; c++) {
        int capacity = (c < array.chunk_capacity) ? per_chunk_capacities[c] : 0;
        array.chunks[c] = create_generic_array_chunk(capacity);
        array.total_elements += array.chunks[c].element_capacity;
    }

    int fill = clamp(num_initial_elements, 0, array.total_elements);
    for (int i = 0; i < fill; i++) {
        generic_element_t *slot = locate(&array, i);
        *slot = typed(GENERIC_TYPE_INT);
        slot->value.int_value = i;
    }
    return array;
}

/* ── Access ────────────────────────────────────────────────────────────── */

/* Returns a copy of element `index`, or an ERROR element if out of range. */
generic_element_t get_element(generic_array_t genarr, const int index)
{
    generic_element_t *slot = locate(&genarr, index);
    return slot ? *slot : create_generic_element(false);
}

generic_array_response_t set_element_int(generic_array_t genarr, const int index, const int value)
{
    generic_element_t e = typed(GENERIC_TYPE_INT);
    e.value.int_value = value;
    return set_slot(genarr, index, e);
}

generic_array_response_t set_element_float(generic_array_t genarr, const int index, const float value)
{
    generic_element_t e = typed(GENERIC_TYPE_FLOAT);
    e.value.float_value = value;
    return set_slot(genarr, index, e);
}

generic_array_response_t set_element_double(generic_array_t genarr, const int index, const double value)
{
    generic_element_t e = typed(GENERIC_TYPE_DOUBLE);
    e.value.double_value = value;
    return set_slot(genarr, index, e);
}

generic_array_response_t set_element_char(generic_array_t genarr, const int index, const char value)
{
    generic_element_t e = typed(GENERIC_TYPE_CHAR);
    e.value.char_value = value;
    return set_slot(genarr, index, e);
}

generic_array_response_t set_element_short(generic_array_t genarr, const int index, const short value)
{
    generic_element_t e = typed(GENERIC_TYPE_SHORT);
    e.value.short_value = value;
    return set_slot(genarr, index, e);
}

generic_array_response_t set_element_bool(generic_array_t genarr, const int index, const bool value)
{
    generic_element_t e = typed(GENERIC_TYPE_BOOL);
    e.value.bool_value = value;
    return set_slot(genarr, index, e);
}

/* Strings longer than MAX_CHAR_ARRAY_LENGTH - 1 characters are truncated. */
generic_array_response_t set_element_string(generic_array_t genarr, const int index, const char value[])
{
    if (value == NULL) {
        return (generic_array_response_t){ .success = false, .array = genarr };
    }

    generic_element_t e = typed(GENERIC_TYPE_STRING);
    strncpy(e.value.string_value, value, MAX_CHAR_ARRAY_LENGTH - 1);
    e.value.string_value[MAX_CHAR_ARRAY_LENGTH - 1] = '\0';
    return set_slot(genarr, index, e);
}

/* ── Comparison ────────────────────────────────────────────────────────── */

/* Equal if the types match and the active union member matches. Two VOID or
 * two ERROR elements are equal (they carry no value). */
bool is_equal_element(generic_element_t elem1, generic_element_t elem2)
{
    if (elem1.type != elem2.type) {
        return false;
    }

    switch (elem1.type) {
    case GENERIC_TYPE_INT:    return elem1.value.int_value == elem2.value.int_value;
    case GENERIC_TYPE_FLOAT:  return elem1.value.float_value == elem2.value.float_value;
    case GENERIC_TYPE_DOUBLE: return elem1.value.double_value == elem2.value.double_value;
    case GENERIC_TYPE_CHAR:   return elem1.value.char_value == elem2.value.char_value;
    case GENERIC_TYPE_SHORT:  return elem1.value.short_value == elem2.value.short_value;
    case GENERIC_TYPE_BOOL:   return elem1.value.bool_value == elem2.value.bool_value;
    case GENERIC_TYPE_STRING:
        return strncmp(elem1.value.string_value, elem2.value.string_value, MAX_CHAR_ARRAY_LENGTH) == 0;
    default:
        return true; /* VOID or ERROR */
    }
}

/* Arrays are equal when their usable elements match index by index, even if
 * those elements are split across chunks differently. */
bool is_equal(generic_array_t genarr1, generic_array_t genarr2)
{
    if (genarr1.total_elements != genarr2.total_elements) {
        return false;
    }

    for (int i = 0; i < genarr1.total_elements; i++) {
        if (!is_equal_element(get_element(genarr1, i), get_element(genarr2, i))) {
            return false;
        }
    }
    return true;
}
