#include <stdio.h>
#include <string.h>
#include "raylib.h"

#define REQUIRE(x) do { if (!(x)) return __LINE__; } while (0)
int storage_test(void)
{
    REQUIRE(DirectoryExists("./models"));
    REQUIRE(!DirectoryExists("./missing"));
    REQUIRE(GetDirectoryFileCountEx(".", ".obj", true)==1);
    REQUIRE(GetDirectoryFileCountEx(".", ".obj", false)==0);
    FilePathList files = LoadDirectoryFilesEx("models",".mtl",false);
    REQUIRE(files.count==1 && !strcmp(files.paths[0],"models/paint.mtl"));
    UnloadDirectoryFiles(files);
    REQUIRE(ChangeDirectory("models")==0);
    REQUIRE(FileExists("triangle.obj") && FileExists("../tone.wav"));
    REQUIRE(!FileExists("../../tone.wav") && ChangeDirectory("..")==0);
    REQUIRE(!strcmp(GetWorkingDirectory(),"/"));
    REQUIRE(FileCopy("missing","bad") != 0);
    REQUIRE(MakeDirectory("slot1/maps")==0);
    REQUIRE(!FileCopy("message.txt","slot1/source"));
    REQUIRE(!FileMove("slot1/source","slot1/maps/copy"));
    REQUIRE(!FileExists("slot1/source") && GetFileLength("slot1/maps/copy")==6);
    REQUIRE(!FileRename("slot1/maps/copy","temp"));
    REQUIRE(!FileRemove("temp") && !FileExists("temp"));
    REQUIRE(FileRemove("tone.wav") != 0);
    FILE *f = fopen("sample","wb");
    REQUIRE(f && fwrite("abc",1,3,f)==3 && !fclose(f));
    f = fopen("sample","ab");
    REQUIRE(f && fputc('d',f)=='d' && !fclose(f));
    f = fopen("sample","rb");
    REQUIRE(f && !fseek(f,-2,SEEK_END) && fgetc(f)=='c' && !fclose(f));
    REQUIRE(!FileRemove("sample"));
    Model model = LoadModel("models/triangle.obj");
    REQUIRE(IsModelValid(model) && model.meshCount==1 && model.meshes[0].vertexCount==3);
    REQUIRE(model.materials[model.meshMaterial[0]].maps[MATERIAL_MAP_ALBEDO].color.g==102);
    UnloadModel(model);
    REQUIRE(!strcmp(GetWorkingDirectory(),"/"));
    return 0;
}
