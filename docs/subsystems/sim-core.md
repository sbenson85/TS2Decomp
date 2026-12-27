# Simulator core: small classes of the simulator's COM director (subsystem notes)

## The classes only the COM factories make (lane 261226g)

`cTSSimCOMDirector` registers a factory for each of these; nothing else constructs them. Each is a real class with the compiler's vtables,
the factory is a public static `Create()` in the class (the only hook), and every other slot is in effect through our own tables.
Rows: `db/status/TSSimCOMDirectorClasses.jsonl` (`cTSTreeProperties::Create` in its class's group).

| Class | COM class | Factory | Source | What it is |
|---|---|---|---|---|
| `cTSShoppingCart` | `0xf1ccc548` | `0x47f9c0` | `src/ts/cTSShoppingCart` | what a family buys in the clothing, jewelry and collar dialogs |
| `cTSOCLShoppingCart` | `0x31d1ad09` | `0x47f870` | same | what a rack in the family's own shop is stocked with |
| `cTSBusinessObject` | `0xf0985fc6` | `0x47db40` | `src/ts/cTSBusinessObject` | the business of one lot for the windows that show it; the owner and wage helpers are in `src/ts/BusinessLotQueries` |
| `cTSNewNeighborhoodSpecification` | `0xcd9e27e2` | `0x473de0` | `src/ts/cTSNewNeighborhoodSpecification` | what the player asked for in the new-neighbourhood dialog (interface: `src/ts/cITSNewNeighborhoodSpecification.h`) |
| `cTSMissingObject` | `0x5b7ebdb1` | `0x4cbaf0` | `src/ts/cTSMissingObject` | an object of a saved lot whose definition the game no longer has, or has changed |
| `cTSSimLoopProbe` | `0x01043952` | `0x4de850` | `src/ts/cTSSimLoopProbe` | how long each object took in each of the last loops; nothing in the game asks for one |
| `nTSBusiness::cExpenseReport` | `0x50aa5f56` | `0x50cc80` | `src/ts/cTSBusinessExpenseReport` | a business's income and expenses on one day |
| `cTSTreeProperties` | in its header | `0x41c320` | `src/ts/cTSTreeProperties` | a behaviour tree's properties, made without an owner |
| `cTSInteractionContainer` | `0xdacfb8d6` | `0x450b00` | `src/ts/cTSInteractionContainer` | the interactions a pie menu shows (lane 261226q; interface: `src/ts/cITSInteractionContainer.h`) |

### The carts and the rack's token
- `cTSShoppingCartBase` (`+0`, and `cITSShoppingCart` at `+8`) is abstract: slots 11, 20 and 27 (`CanCheckOut`, `GetChangedCount`, `CheckOut`) are the
  two carts' own.
- A rack's stock is one token in the inventory of the shop's lot (`cTSShoppingToken`, a view of a `cITSInventoryToken`). Its 16-bit
  properties: 0 the neighbour, 5 the product (1 or 3), 9 the category, 10 the category's index, 11 and 12 the two prices, from 13 on eight for
  each piece (its resource key, low half first).
- `LoadPlan` looks for a token with the same product, category and prices (one filter for clothing, one for collars); `CheckOut` changes that
  token, adds one, or, with no pieces left, clears it and purges the inventory.

### The expense report
- The report keeps the least and the most income, expense and profit had come to; an empty one has the least above the most (`IsEmpty`).
- `cIExpenseReport` has two `Merge` overloads; MSVC lays overloads out in reverse, so the reference one (slot 15) is declared first.

### The interactions of a pie menu
- `cTSUIBridge::CreateInteractions` asks for a container and fills it, `ListInteractions` adds those of a second object, and
  `cTSMainToolbar::OpenPieMenu` sorts it and shows it.
- `Sort` takes a key and puts the highest first; equal ones keep their order. Key 0 is the interaction's word +0x34, which its check tree
  leaves in the actor's attribute `0x68`: the order in the menu. Key 1 is the priority, compared signed; no caller was found that asks
  for it.
- The functions `Sort` reaches between `0x44d1a0` and `0x44f370` are `std::stable_sort`'s for the two orders: library code, no rows. `Sort` compiles to the
  original's bytes, call targets aside, as do its helpers `0x44dad0` and `0x44dd70` (`libmatch.py --add-objects`, dry run).

### Tests
`tests/ts_shopping_carts.cpp`, `tests/ts_sim_com_director_classes.cpp`, `tests/ts_business_expense_report.cpp` and
`tests/ts_interaction_container.cpp`; shared parts in
`tests/ts_sim_com_director_fx.h` (each side's object from its own factory, called through its own tables).
