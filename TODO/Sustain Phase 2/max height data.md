
# Max height data

Re: `CELL/MHDT` and `WRLD/MHDT`:

Bethesda generates max height data for each cell one at a time: they'll load that cell (and its surroundings per `uGrids To Load`) and then do Havok raycasts at each landscape vertex, basically, to build the cell's grid of heights. There are faster ways to do this, which I could explore once I reimplement my NIF library and implement loading Havok collision data. (I don't want to do this now, given the fundamental issues with my NIF loading code re: not being able to save data back out; I don't want to build more stuff on a broken foundation in service to some relatively low-importance data. So, Phase 2 is the appropriate time for working on this.)

## Potential optimizations DovahKit could use

### Faster loading

AFAICT the CK is loading cells the same way it normally does. I don't know if it skips graphics, but I'm skeptical given that I saw e.g. calls to `BGSGrassManager` and whatnot in there. So one good optimization would be to skip the lion's share of asset loads: don't load grass, don't load textures, and bail out of loading NIFs early if their root node doesn't have an easily identified `BSXFlags` with the Havok bit set.

### Repeated but incremental raycasting

Theoretically, you could preassign every cell an empty grid of floating-point heights, along with a 9-bit mask indicating generation state. Then, when you're generating max heights for some cell *A*, you load it and the eight cells bordering it, and do your raycasts across *all nine cells* and store the heights you see, for *all nine cells.* For *A*, you set all nine bits (indicating that you've gathered max heights for *A* itself, and for all cells bordering it). For the cells bordering it, you set the bits indicating which adjacent cells were loaded. So for example if cell *B* is to the east of *A*, then we set the following bits for *B*: self, north, northwest, west, southwest, south.

Then, when we revisit *B*, we can skip loading the landscape and refs within *B* and the cells to the north, northwest, west, southwest, and south. Instead, we only load the cells to the northeast, east, and southeast of *B*, and repeat raycasts within *B*'s area, storing hit positions only if they're higher than the previously seen hit positions within *B*.

The effect of this is that you're doing raycasts multiple times within each cell, but you never have to load a cell (or its refs and assets) more than once, *and* you're raycasting against less stuff each time you visit a cell.

This algorithm can be generalized to any distance, in cells, out from a target, e.g. instead of handling a 3x3 area of cells with a 9-bit mask, you could do a 5x5 area of cells with a 25-bit mask.

### Better raycasting

It seems(?) like the raycast they use (`hkpAllCdPointTempCollector`) gathers all hits downward from the cast position, and then searches for the nearest one. If you're implementing the raycast yourself, you could write something that only even bothers to keep track of the nearest hit.