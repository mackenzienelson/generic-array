# Generic Array

A chunked array in C where each element can hold a different type (an `int`, `float`, `double`, `char`, `short`, `bool`, or short string), so one array can store something like `[4, 1.2, "hi", true]`. It's built with **tagged unions** and uses no heap memory. Passes **15/15** of the course test groups and runs clean under Valgrind and AddressSanitizer.

## How It Works

### Tagged unions

Each element stores a type tag alongside a union of every supported type:

```c
typedef struct {
    generic_type_t type;          // INT, FLOAT, ..., STRING, VOID, or ERROR
    union {
        int    int_value;
        float  float_value;
        double double_value;
        char   char_value;
        short  short_value;
        bool   bool_value;
        char   string_value[8];
    } value;
} generic_element_t;
```

The tag says which member of the union currently holds the value. This is the same technique interpreters and JSON libraries use to represent dynamically typed values in C.

### Chunks and slot states

The array is a fixed set of chunks, each with its own capacity, and every slot is in one of three states:

```
chunk 0: [ 0  1  2  VOID VOID | ERROR ERROR ... ]   capacity 5
chunk 1: [ ERROR ERROR ...                       ]   capacity 0
chunk 2: [ 3  4  VOID         | ERROR ERROR ... ]   capacity 3
```

| State | Meaning |
|---|---|
| **typed** | Holds a value |
| **VOID** | Usable, but nothing has been stored yet |
| **ERROR** | Past its chunk's capacity, so it can never be read or written |

Indexes only count usable slots, so in the example above, index 3 is the first slot of chunk 2. Two arrays are equal if their usable elements match in order, even if the chunks are laid out differently.

### Value semantics

The whole array is a single plain struct with no pointers and no `malloc`, and every function takes it by value. Setters return a `{ success, array }` pair containing the updated copy instead of changing their input, which works more like a functional language than typical C.

## Design

Every lookup goes through one helper that turns a logical index into a pointer to its slot. All seven typed setters (`set_element_int`, `set_element_float`, ...) build a tagged element and pass it to a single `set_slot` function, which handles the range check, the ERROR check, and the write. Supporting a new type means adding one union member and one short setter, with no new lookup or validation logic.

## API

```c
generic_array_t   create_generic_array(int num_chunks, const int capacities[], int num_initial_ints);
generic_element_t get_element(generic_array_t arr, int index);     // ERROR element if out of range

generic_array_response_t set_element_int   (generic_array_t arr, int index, int value);
generic_array_response_t set_element_float (generic_array_t arr, int index, float value);
generic_array_response_t set_element_double(generic_array_t arr, int index, double value);
generic_array_response_t set_element_char  (generic_array_t arr, int index, char value);
generic_array_response_t set_element_short (generic_array_t arr, int index, short value);
generic_array_response_t set_element_bool  (generic_array_t arr, int index, bool value);
generic_array_response_t set_element_string(generic_array_t arr, int index, const char value[]);

bool is_equal_element(generic_element_t a, generic_element_t b);
bool is_equal(generic_array_t a, generic_array_t b);
```

```c
int caps[] = {3, 2};
generic_array_t arr = create_generic_array(2, caps, 0);   // 5 VOID slots

generic_array_response_t r = set_element_int(arr, 0, 4);
r = set_element_double(r.array, 1, 1.2);
r = set_element_string(r.array, 3, "hi");                 // index 3 = chunk 1, slot 0
arr = r.array;
```

Full documentation is in `genarraylib.h`.

## Testing

```bash
make check      # builds and runs the test driver
make valgrind   # the same tests under Valgrind
```

## Key Files

| File | Description |
|---|---|
| `genarraylib.c` | Implementation (this project) |
| `genarraylib.h` | Types, limits, and API (provided by the course) |
| `driver.c` | Test driver (provided by the course) |

## Acknowledgments

Built for CMPSC 311 (Systems Programming) at Penn State. The header and test driver were provided by the course.
