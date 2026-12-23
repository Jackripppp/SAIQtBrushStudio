# SAI 1.1.0 brush research — reference notes

The supplied installation archives contained SAI 1.1.0 application files and brush configuration/resource files. The original executable was not run and no proprietary code was extracted.

Observed preset fields include `brsize`, `brsizesc`, `depth`, `f_prs2dp`, `f_prs2sz`, `f_prs2bl`, `prsfeel`, `szmin`, `dpmin`, `dpmax`, `bfval`, `txval`, `quality`, `blend`, `water`, `stretch`, `smooth`, `edgehdns`, `f_keepopac`, `brfnam`, `texnam`, `brwav`, `drawmode`, `tabflt`, and `tabflt_prs`.

These names and stored values are evidence of configuration controls, not proof of the exact rendering equations. The current implementation maps only pressure-to-size, pressure-to-opacity, mask amount, texture amount, spacing, and a separate provisional stabilizer.

The original SAI `.sai` file format has not been reverse-engineered by this prototype. Native document support must be treated as a separate engineering task.
