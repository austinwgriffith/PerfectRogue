#include <stdint.h>
#include <math.h>
#define PAINT_MAX 22
typedef struct {int id,scale,turn,u,v;} Paint;
typedef struct {
 Paint paint[PAINT_MAX];
 int light[12][5];
 int power,ambient,radius,rgb[3],material[3],numLights,flight,lights[12][2];
} StudioRoom;
typedef struct {int paint[3],area,n,top,base,y[32],x[32],z[32],tri[30][3];} StudioShape;
extern StudioRoom studio[48];
extern StudioShape shapes[256];
extern int shapeCount;

