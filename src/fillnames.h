// Complete, fixed configurations. The zero entry is the unmodified renderer.
enum FillCase { F_OFF,
    F_CONTROL,F_LOCKTEST,F_NODITHERTEST,F_FENCETEST,F_LOCAL,F_BANDS,
    F_LARGE,F_PREPASS,F_CROP,F_CORNERS,F_REJECT,F_HIDDEN,
    F_WALLS,F_BILINEAR,F_NEAREST,F_MIPLINEAR,F_FXFILTER,F_WATERFILTER,
    F_WALLFILTER,F_AFFINEFX,F_LOCKCLEAR,F_CPUCLEAR,F_FLIP,F_WATERZ,
    F_ADDFX,F_NODITHER,F_P0,F_P1,F_P2,F_P3,
    F_P4,F_P5,F_P6,F_P7,F_P8,F_P9,
    F_BLENDFAST,F_MATERIAL,F_FENCES,F_VQ128,F_RGB128
};
static const char *fillNames[]={"off",
    "control","locktest","nodithertest","fencetest","local","bands",
    "large","prepass","crop","corners","reject","hidden",
    "walls","bilinear","nearest","miplinear","fxfilter","waterfilter",
    "wallfilter","affinefx","lockclear","cpuclear","flip","waterz",
    "addfx","nodither","p0","p1","p2","p3",
    "p4","p5","p6","p7","p8","p9",
    "blendfast","material","fences","vq128","rgb128",NULL
};
static int fillCase,fill;
static int fillControl(){return fillCase>=F_CONTROL&&fillCase<=F_FENCETEST;}
static int fillPerspective(){return fill>=F_P0&&fill<=F_P9?fill-F_P0:3;}
static int fillFilter(){
    return fill==F_BILINEAR?2:fill==F_NEAREST?0:
           (fill==F_MIPLINEAR||fill==F_BLENDFAST)?4:5;
}
