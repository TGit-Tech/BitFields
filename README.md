# BitFieldMemory

A compact persistent memory manager for Arduino that stores user-defined data structures as continuously packed bits in EEPROM (or another persistent-memory backend).

`BitFieldMemory` lets an application define its own data types, assign those types to persistent data UIDs, and read or write individual fields without reserving fixed-size records or byte-aligning every field.

The result is efficient use of limited EEPROM space.

## Features

- User-defined data types and field widths.
- Signed and unsigned integer fields.
- Continuous bit packing with no byte-alignment requirement.
- One-byte persistent type assignment per data UID.
- Automatic allocation and memory tracking.
- Deleted data definitions can be reassigned to a different type.
- Reassignment automatically expands or contracts the packed data pool while preserving subsequent records.
- EEPROM is the default backend, with virtual read/write functions for alternative memory implementations.
- No dynamic allocation required for the field definitions.

## How it works

There are two parts to the persistent memory layout.

### 1. Data definition table

Each data UID has one byte identifying its assigned data type.

The definition table grows downward from `EndAddr`.

For example:

| Data UID | Stored type |
|---:|---:|
| 0 | 0x00 |
| 1 | 0x01 |
| 2 | 0xFE |
| 3 | 0x02 |
| 4 | 0x00 |

Each assigned UID consumes one byte, regardless of the size of its data.

### 2. Packed data pool

The actual field data is stored continuously, beginning at `StartAddr`.

The data is packed bit-by-bit according to the field widths registered for each data type.

Fields do not need to start or end on byte boundaries. This avoids wasted space caused by conventional byte-aligned structures.

### EEPROM cost

The total allocation is:

**1 byte per data UID + the sum of the assigned data types' field widths.**

The implementation also maintains a small amount of unused capacity as a buffer when checking new allocations.

## Data type definitions

A data type is defined using an array of integers.

- Positive values specify unsigned field widths.
- Negative values specify signed field widths.
- Each array element represents one field.
- The absolute value specifies the number of bits allocated to that field.

Example:

```cpp
constexpr int BFONOFF[] = {6, 1, 1};
constexpr int BFSONAR[] = {6, 1, 6, 1, 1, 3, -11};
constexpr int BFANAIN[] = {4, 1, -16, -11, 3};
```

These definitions allocate:

| Data type | Fields | Total bits |
|---|---:|---:|
| BFONOFF | 3 | 8 |
| BFSONAR | 7 | 29 |
| BFANAIN | 5 | 35 |

Supported field widths:

- Unsigned: 1–15 bits.
- Signed: 1–16 bits.
- A zero-width field is also permitted.

The total field allocation for one data type cannot exceed 255 bits, and a data type cannot contain more than 255 fields.

### Registering data types

The application registers each data type in RAM during initialization:

```cpp
bfm.defineDataType(DTONOFF, BFONOFF);
bfm.defineDataType(DTSONAR, BFSONAR);
bfm.defineDataType(DTANAIN, BFANAIN);
```

The data type number is the persistent identifier stored in the data definition table.

The definition arrays are referenced by the manager, not copied. Keep them available for the lifetime of the `BitFields` object. Global `constexpr` arrays are a convenient way to do this.

## Assigning data UIDs

A data UID identifies one persistent data block.

Assign a data type to a UID with:

```cpp
bfm.dataDef(DTONOFF, 0);
bfm.dataDef(DTSONAR, 1);
bfm.dataDef(DTANAIN, 2);
```

The call returns `true` when the assignment succeeds.

Calling `dataDef(dataType, dataUID)` again with the same assignment is valid. This makes it useful to check persistent assignments during startup.

If a UID is already assigned to a different active data type, the call returns `false`.

### UID gaps

UIDs do not have to be assigned consecutively, but avoiding gaps is recommended.

For example, assigning UID 3 when UID 2 has never been assigned requires the intervening definition-table position to be marked with `DEL0BITS` (`0xFE`).

These markers preserve the relationship between UID numbers and their definition-table positions without allocating any data bits.

### Reading an assigned data type

```cpp
uint8_t dataType = bfm.dataDef(dataUID);
```

This returns the raw stored definition byte. A deleted definition retains its deleted flag in this returned value.

## Reading and writing fields

The basic API is:

```cpp
bfm.set(dataUID, dataType, fieldIdx, value);
bfm.get(dataUID, dataType, fieldIdx);
```

`set()` returns `true` when the field is valid and the value fits its defined bit width. It returns `false` for an invalid UID, type, field index, or value range.

`get()` returns the field value as an `int`. On error, it returns zero; use the configured debug output to identify the error.

### Field aliases

For readability, the application can define aliases using the data type and field index.

```cpp
#define DTONOFF     0
#define ONOFFPIN    DTONOFF, 0
#define ONOFFPULLUP DTONOFF, 1
#define ONOFFACTLOW DTONOFF, 2
```

Then field access becomes:

```cpp
bfm.set(0, ONOFFPIN, 33);
bfm.set(0, ONOFFACTLOW, true);

int pin = bfm.get(0, ONOFFPIN);
int activeLow = bfm.get(0, ONOFFACTLOW);
```

The aliases are a convenience for keeping the data type and field index together. The manager still validates that the requested field belongs to the assigned data type.

## Deleting and reassigning data

A data UID can be deleted with:

```cpp
bfm.dataDel(dataUID);
```

Deletion sets bit 7 of the stored definition byte. The original data type is retained in the lower seven bits.

A deleted allocation is not immediately reclaimed. It remains part of the packed data layout until the UID is reassigned.

To assign a new data type:

```cpp
bfm.dataDel(1);
bfm.dataDef(DTONOFF, 1);
```

The manager compares the old and new allocation sizes and adjusts the packed data pool accordingly.

- If the new definition is larger, subsequent data is shifted to make room.
- If the new definition is smaller, subsequent data is shifted to close the space.
- If both definitions use the same number of bits, no data movement is needed.

The data belonging to subsequent UIDs is preserved during this operation.

After reassignment, initialize the fields of the newly assigned data block before relying on their values. Reassignment changes the allocation; it does not establish application-specific default values.

## Persistent definition compatibility

**This is important when retaining EEPROM data across firmware updates.**

The data type numbers and their associated field definitions are part of the persistent memory format.

Once a data type has been used in persistent memory:

- Do not change its field widths.
- Do not change the order of its fields.
- Do not change the meaning of its fields without a compatible migration.
- Do not remove a previously used data type from the registered definitions.
- Do not reuse an existing data type number for a different definition.

Adding new data types is fine, provided existing type numbers and definitions remain unchanged.

If an existing definition must be changed, use a new data type number and migrate or reinitialize the affected persistent data as appropriate.

Changing an established definition without handling the existing data can result in incorrect field interpretation and data corruption.

## Definition byte values

The definition table uses the following byte ranges:

| Byte value | Meaning |
|---|---|
| `0x00–0x7D` | Active data type definitions |
| `0x80–0xFD` | Deleted definitions; lower seven bits retain the original type |
| `0xFE` | `DEL0BITS` — zero-allocation marker |
| `0xFF` | Never allocated |

Type IDs `0x7E` and `0x7F` are reserved. This prevents deleted markers from colliding with the special `0xFE` and `0xFF` values.

There are 126 usable data type IDs: 0 through 125.

## Memory management functions

### `calcfreeBits()`

Calculates the remaining free capacity in bits based on the current persistent definition table.

The result is cached internally after the first calculation and updated by allocation and reassignment operations.

### `resetMemory()`

```cpp
bfm.resetMemory();
```

Resets the configured memory range to `0xFF` and invalidates the cached free-space count.

**Warning:** This erases all definitions and packed data in the configured memory range.

## Using a different memory backend

`BitFields` uses Arduino EEPROM by default:

```cpp
protected:
  virtual uint8_t pmemRead(int _addr) {
    return EEPROM.read(_addr);
  }

  virtual void pmemWrite(int _addr, uint8_t _value) {
    EEPROM.update(_addr, _value);
  }
```

Both functions are virtual, allowing an application to provide another memory backend.

For example, a RAM-backed implementation is useful for testing:

```cpp
class bfMem : public BitFields<3> {
public:
  bfMem() : BitFields<3>(0, 0x02FF) {
    memset(RAM_EEPROM, 0xFF, sizeof(RAM_EEPROM));
  }

protected:
  uint8_t pmemRead(int addr) override {
    return RAM_EEPROM[addr];
  }

  void pmemWrite(int addr, uint8_t value) override {
    RAM_EEPROM[addr] = value;
  }

private:
  uint8_t RAM_EEPROM[0x0300];
};
```

The same `BitFields` interface is used regardless of the underlying storage implementation.

## Basic initialization example

```cpp
#include "BitFieldMemory.h"

#define DATATYPESDEFINED 3

BitFields<DATATYPESDEFINED> bfm(0, 0x02FF);

constexpr int BFONOFF[] = {6, 1, 1};
constexpr int BFSONAR[] = {6, 1, 6, 1, 1, 3, -11};
constexpr int BFANAIN[] = {4, 1, -16, -11, 3};

#define DTONOFF 0
#define DTSONAR 1
#define DTANAIN 2

#define ONOFFPIN    DTONOFF, 0
#define ONOFFACTLOW DTONOFF, 2

#define SNRTPIN   DTSONAR, 0
#define SNROFFSET DTSONAR, 6

void setup() {
  Serial.begin(115200);

  // Register the data type definitions.
  bfm.defineDataType(DTONOFF, BFONOFF);
  bfm.defineDataType(DTSONAR, BFSONAR);
  bfm.defineDataType(DTANAIN, BFANAIN);

  // Assign persistent UIDs.
  if (!bfm.dataDef(DTONOFF, 0)) return;
  if (!bfm.dataDef(DTSONAR, 1)) return;
  if (!bfm.dataDef(DTANAIN, 2)) return;

  // Write field values.
  if (!bfm.set(0, ONOFFPIN, 33)) return;
  if (!bfm.set(0, ONOFFACTLOW, true)) return;

  if (!bfm.set(1, SNRTPIN, 20)) return;
  if (!bfm.set(1, SNROFFSET, -280)) return;

  // Read field values.
  Serial.println(bfm.get(0, ONOFFPIN));
  Serial.println(bfm.get(0, ONOFFACTLOW));

  Serial.println(bfm.get(1, SNRTPIN));
  Serial.println(bfm.get(1, SNROFFSET));
}

void loop() {
}
```

## Requirements

- Arduino-compatible C++ compiler.
- Arduino EEPROM library for the default backend.
- `TGTDB.h` for the project's debug/error reporting macros.

The memory manager can also be derived from to provide a different persistent-memory backend.

---

**BitFieldMemory** provides a way to define application-specific persistent data without committing to fixed-size structures or wasting EEPROM on byte alignment. The application defines the data; the manager handles its compact storage and allocation.