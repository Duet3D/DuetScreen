# Known issues

Bugs and limits that are known and not yet fixed, each with what happens, when, and any way around it.

## On the screen


## In development

- **Many comments in the code don't follow the [Doxygen rules](devel/CODE_RULES.md#comments)**: members documented with trailing `//` comments, `@brief`, parameters and return values left undocumented, summaries without a full stop. They are to be refactored, in changes of their own.
- **The pictures in [XML_UI_API.md](XML_UI_API.md)** come from tests fed recorded object models, not the simulated Duet that other docs pictures use.
- **`scripts/generate_gifs.py` rewrites every GIF** each run, rather than only those whose frames changed beyond a tolerance.
- **[DEVELOPMENT.md](devel/DEVELOPMENT.md#running-the-tracy-profiler) links tracy's build instructions as `manual/tracy.md`**, which tracy doesn't have; its manual is `manual/tracy.tex`.
