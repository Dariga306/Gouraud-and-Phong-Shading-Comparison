#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <limits>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#define GLM_FORCE_RADIANS
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

struct TriFace { int a,b,c; };
static void framebuffer_size_callback(GLFWwindow* w,int x,int y){ glViewport(0,0,x,y); }

static bool g_autoCam=false,g_rotL=false,g_wire=false,g_toggleProj=false,g_toggleUp=false,g_toggleShade=false,g_changeMat=false,g_resetRequested=false,g_exitRequested=false;
static void key_callback(GLFWwindow* window,int key,int scancode,int action,int mods){
    if(action!=GLFW_PRESS)return;
    if(key==GLFW_KEY_SPACE)g_autoCam=!g_autoCam;
    if(key==GLFW_KEY_L)g_rotL=!g_rotL;
    if(key==GLFW_KEY_T)g_wire=!g_wire;
    if(key==GLFW_KEY_P)g_toggleProj=true;
    if(key==GLFW_KEY_O)g_toggleUp=true;
    if(key==GLFW_KEY_G)g_toggleShade=true;
    if(key==GLFW_KEY_M)g_changeMat=true;
    if(key==GLFW_KEY_R)g_resetRequested=true;
    if(key==GLFW_KEY_ESCAPE)g_exitRequested=true;
}

bool load_smf(const std::string&p,std::vector<glm::vec3>&v,std::vector<TriFace>&f){
    std::ifstream in(p); if(!in)return false; std::string line;
    while(std::getline(in,line)){ if(line.empty())continue; size_t s=line.find_first_not_of(" \t\r\n"); if(s==std::string::npos)continue; if(line[s]=='#')continue;
        std::istringstream iss(line.substr(s)); std::string t; iss>>t;
        if(t=="v"){float x,y,z;if(iss>>x>>y>>z)v.emplace_back(x,y,z);}
        else if(t=="f"){int a,b,c;if(iss>>a>>b>>c)f.push_back({a,b,c});}}
    if(v.empty()||f.empty())return false; int maxI=-1,minI=std::numeric_limits<int>::max();
    for(auto&i:f){maxI=std::max({maxI,i.a,i.b,i.c});minI=std::min({minI,i.a,i.b,i.c});}
    if(minI>=1&&maxI==(int)v.size())for(auto&i:f){i.a--;i.b--;i.c--;}
    for(auto&i:f){if(i.a<0||i.b<0||i.c<0||i.a>=v.size()||i.b>=v.size()||i.c>=v.size())return false;}return true;
}

GLuint sh(GLenum t,const char*s){GLuint x=glCreateShader(t);glShaderSource(x,1,&s,nullptr);glCompileShader(x);GLint ok;glGetShaderiv(x,GL_COMPILE_STATUS,&ok);if(!ok){GLint l;glGetShaderiv(x,GL_INFO_LOG_LENGTH,&l);std::string b(l,'\0');glGetShaderInfoLog(x,l,nullptr,&b[0]);std::cerr<<b<<"\n";glDeleteShader(x);return 0;}return x;}
bool linkProg(GLuint p){GLint ok;glLinkProgram(p);glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){GLint l;glGetProgramiv(p,GL_INFO_LOG_LENGTH,&l);std::string b(l,'\0');glGetProgramInfoLog(p,l,nullptr,&b[0]);std::cerr<<b<<"\n";return false;}return true;}

const char* gvs=R"(#version 330 core
layout(location=0)in vec3 aPos;layout(location=1)in vec3 aN;uniform mat4 uM,uV,uP;uniform mat3 uNrm;
struct M{vec3 A;vec3 D;vec3 S;float sh;};uniform M m;
struct L{vec3 p;vec3 A;vec3 D;vec3 S;bool e;};uniform L l0,l1;uniform vec3 vP;out vec3 c;
vec3 Lc(L Ls,vec3 P,vec3 n,vec3 v){if(!Ls.e)return vec3(0);vec3 d=normalize(Ls.p-P);float df=max(dot(n,d),0);vec3 h=normalize(d+v);
float sp=pow(max(dot(n,h),0),m.sh);return Ls.A*m.A+Ls.D*m.D*df+Ls.S*m.S*sp;}
void main(){vec4 wP=uM*vec4(aPos,1);vec3 P=wP.xyz;vec3 N=normalize(uNrm*aN);vec3 V=normalize(vP-P);
c=Lc(l0,P,N,V)+Lc(l1,P,N,V);gl_Position=uP*uV*wP;})";
const char* gfs=R"(#version 330 core
in vec3 c;out vec4 o;void main(){o=vec4(clamp(c,0,1),1);})";
const char* pvs=R"(#version 330 core
layout(location=0)in vec3 aPos;layout(location=1)in vec3 aN;uniform mat4 uM,uV,uP;uniform mat3 uNrm;out vec3 P,N;
void main(){vec4 wP=uM*vec4(aPos,1);P=wP.xyz;N=normalize(uNrm*aN);gl_Position=uP*uV*wP;})";
const char* pfs=R"(#version 330 core
in vec3 P,N;out vec4 o;struct M{vec3 A;vec3 D;vec3 S;float sh;};uniform M m;
struct L{vec3 p;vec3 A;vec3 D;vec3 S;bool e;};uniform L l0,l1;uniform vec3 vP;
vec3 Lc(L Ls,vec3 P,vec3 n,vec3 v){if(!Ls.e)return vec3(0);vec3 d=normalize(Ls.p-P);float df=max(dot(n,d),0);vec3 h=normalize(d+v);
float sp=pow(max(dot(n,h),0),m.sh);return Ls.A*m.A+Ls.D*m.D*df+Ls.S*m.S*sp;}
void main(){vec3 n=normalize(N),v=normalize(vP-P);vec3 col=Lc(l0,P,n,v)+Lc(l1,P,n,v);o=vec4(clamp(col,0,1),1);})";

float clampf(float v,float a,float b){return v<a?a:(v>b?b:v);}
float lerp(float a,float b,float t){return a+(b-a)*t;}
struct Mat{glm::vec3 A,D,S;float sh;};struct Lt{glm::vec3 p,A,D,S;int e;};
void setM(GLuint p,const std::string&n,const Mat&m){std::string b=n+".";glUniform3fv(glGetUniformLocation(p,(b+"A").c_str()),1,glm::value_ptr(m.A));
glUniform3fv(glGetUniformLocation(p,(b+"D").c_str()),1,glm::value_ptr(m.D));
glUniform3fv(glGetUniformLocation(p,(b+"S").c_str()),1,glm::value_ptr(m.S));
glUniform1f(glGetUniformLocation(p,(b+"sh").c_str()),m.sh);}
void setL(GLuint p,const std::string&n,const Lt&l){std::string b=n+".";glUniform3fv(glGetUniformLocation(p,(b+"p").c_str()),1,glm::value_ptr(l.p));
glUniform3fv(glGetUniformLocation(p,(b+"A").c_str()),1,glm::value_ptr(l.A));
glUniform3fv(glGetUniformLocation(p,(b+"D").c_str()),1,glm::value_ptr(l.D));
glUniform3fv(glGetUniformLocation(p,(b+"S").c_str()),1,glm::value_ptr(l.S));
glUniform1i(glGetUniformLocation(p,(b+"e").c_str()),l.e);}

int main(int c,char**v){
    if(c<2)return 0;
    std::vector<glm::vec3>V;std::vector<TriFace>F;if(!load_smf(v[1],V,F))return-1;
    std::vector<glm::vec3>VN(V.size(),glm::vec3(0.0f));
    for(auto&i:F){glm::vec3 A=V[i.a],B=V[i.b],C=V[i.c];glm::vec3 N=glm::cross(B-A,C-A);if(glm::length(N)<1e-9f)N={0,0,1};else N=glm::normalize(N);VN[i.a]+=N;VN[i.b]+=N;VN[i.c]+=N;}
    for(auto&n:VN){if(glm::length(n)<1e-9f)n={0,0,1};else n=glm::normalize(n);}
    std::vector<float>B;B.reserve(F.size()*3*6);
    for(auto&f:F){for(int i:{f.a,f.b,f.c}){auto&p=V[i];auto&n=VN[i];B.insert(B.end(),{p.x,p.y,p.z,n.x,n.y,n.z});}}
    if(!glfwInit())return-1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow*w=glfwCreateWindow(1280,800,"Part2 Pro",0,0);if(!w){glfwTerminate();return-1;}
    glfwMakeContextCurrent(w);glewExperimental=GL_TRUE;if(glewInit()!=GLEW_OK)return-1;
    glfwSetFramebufferSizeCallback(w,framebuffer_size_callback);glfwSetKeyCallback(w,key_callback);
    glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);glCullFace(GL_BACK);
    GLuint vao,vbo;glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,B.size()*sizeof(float),B.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)0);glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float)));glEnableVertexAttribArray(1);glBindVertexArray(0);
    GLuint vg=sh(GL_VERTEX_SHADER,gvs),fg=sh(GL_FRAGMENT_SHADER,gfs),pg=glCreateProgram();glAttachShader(pg,vg);glAttachShader(pg,fg);linkProg(pg);glDeleteShader(vg);glDeleteShader(fg);
    GLuint vp=sh(GL_VERTEX_SHADER,pvs),fp=sh(GL_FRAGMENT_SHADER,pfs),pp=glCreateProgram();glAttachShader(pp,vp);glAttachShader(pp,fp);linkProg(pp);glDeleteShader(vp);glDeleteShader(fp);
    std::vector<Mat>M={{{0.2f,0.05f,0.05f},{0.8f,0.1f,0.1f},{0.3f,0.3f,0.3f},16.0f},{{0.6f,0.2f,0.2f},{0.9f,0.1f,0.1f},{0.8f,0.8f,0.8f},80.0f},{{0.05f,0.2f,0.05f},{0.1f,0.7f,0.1f},{0.2f,0.2f,0.2f},8.0f}};
    int mI=0;Lt L0,L1;L0.e=1;L1.e=1;
    glm::vec3 minB(1e9f),maxB(-1e9f),C(0);for(auto&p:V){C+=p;minB=glm::min(minB,p);maxB=glm::max(maxB,p);}C/=float(V.size());
    float maxE=std::max({maxB.x-minB.x,maxB.y-minB.y,maxB.z-minB.z});float sc=maxE>0?2.0f/maxE:1;
    float tT=0,tR=2.5f/sc,tH=0,cT=tT,cR=tR,cH=tH,lT=0,lR=2.5f/sc,lH=0,clT=lT,clR=lR,clH=lH;
    bool persp=true,zUp=true;int shM=1;double last=glfwGetTime(),fpsT=0;int fr=0;
    while(!glfwWindowShouldClose(w)){
        double now=glfwGetTime(),dt=now-last;last=now;if(dt<=0)dt=1.0/60.0;
        if(g_exitRequested)glfwSetWindowShouldClose(w,true);
        if(g_toggleProj){persp=!persp;g_toggleProj=false;}
        if(g_toggleUp){zUp=!zUp;g_toggleUp=false;}
        if(g_changeMat){mI=(mI+1)%M.size();g_changeMat=false;}
        if(g_toggleShade){shM=1-shM;g_toggleShade=false;}
        if(g_resetRequested){tT=0;tR=2.5f/sc;tH=0;lT=0;lR=2.5f/sc;lH=0;cT=tT;cR=tR;cH=tH;clT=lT;clR=lR;clH=lH;g_resetRequested=false;}
        bool autoCam=g_autoCam,rotL=g_rotL,wire=g_wire;
        if(glfwGetKey(w,GLFW_KEY_A)==GLFW_PRESS)tT-=glm::radians(60.0f)*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_D)==GLFW_PRESS)tT+=glm::radians(60.0f)*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_W)==GLFW_PRESS)tR-=0.6f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_S)==GLFW_PRESS)tR+=0.6f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_Q)==GLFW_PRESS)tH+=0.36f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_E)==GLFW_PRESS)tH-=0.36f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_LEFT)==GLFW_PRESS)lT-=glm::radians(60.0f)*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_RIGHT)==GLFW_PRESS)lT+=glm::radians(60.0f)*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_UP)==GLFW_PRESS)lH+=0.36f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_DOWN)==GLFW_PRESS)lH-=0.36f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_Z)==GLFW_PRESS)lR-=0.6f*(float)dt;
        if(glfwGetKey(w,GLFW_KEY_X)==GLFW_PRESS)lR+=0.6f*(float)dt;
        if(autoCam)tT+=glm::radians(10.0f)*(float)dt;
        tR=std::clamp(tR,0.05f,10000.0f);tH=std::clamp(tH,-1000.0f,1000.0f);
        float s=std::clamp(4.0f*(float)dt,0.0f,1.0f);cT=lerp(cT,tT,s);cR=lerp(cR,tR,s);cH=lerp(cH,tH,s);
        float sl=std::clamp(6.0f*(float)dt,0.0f,1.0f);clT=lerp(clT,lT,sl);clR=lerp(clR,lR,sl);clH=lerp(clH,lH,sl);
        if(rotL)lT+=glm::radians(20.0f)*(float)dt;
        if(wire)glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);else glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        int wW,wH;glfwGetFramebufferSize(w,&wW,&wH);float asp=wH==0?1.0f:(float)wW/wH;
        glm::vec3 eye,up;if(zUp){eye={C.x+cR*cos(cT),C.y+cR*sin(cT),C.z+cH};up={0,0,1};}else{eye={C.x+cR*cos(cT),C.y+cH,C.z+cR*sin(cT)};up={0,1,0};}
        glm::mat4 view=glm::lookAt(eye,C,up);
        glm::mat4 proj=persp?glm::perspective(glm::radians(45.0f),asp,0.01f,1000.0f):glm::ortho(-2.0f*asp,2.0f*asp,-2.0f,2.0f,-1000.0f,1000.0f);
        glm::mat4 model(1.0f);model=glm::translate(model,-C);model=glm::scale(model,{sc,sc,sc});
        glm::mat3 nrm=glm::transpose(glm::inverse(glm::mat3(model)));
        glm::vec3 L0p=zUp?glm::vec3(C.x+clR*cos(clT),C.y+clR*sin(clT),C.z+clH):glm::vec3(C.x+clR*cos(clT),C.y+clH,C.z+clR*sin(clT));L0.p=L0p;
        glm::vec3 L1p=eye+glm::normalize(C-eye)*(0.4f*glm::length(C-eye));L1.p=L1p;
        L0.A={0.2f};L0.D={0.6f};L0.S={1.0f};L1.A={0.15f};L1.D={0.5f};L1.S={1.0f};
        glClearColor(0.18f,0.18f,0.2f,1.0f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        GLuint p=(shM==0)?pg:pp;glUseProgram(p);
        glUniformMatrix4fv(glGetUniformLocation(p,"uM"),1,GL_FALSE,glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(p,"uV"),1,GL_FALSE,glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(p,"uP"),1,GL_FALSE,glm::value_ptr(proj));
        glUniformMatrix3fv(glGetUniformLocation(p,"uNrm"),1,GL_FALSE,glm::value_ptr(nrm));
        glUniform3fv(glGetUniformLocation(p,"vP"),1,glm::value_ptr(eye));
        setM(p,"m",M[mI]);setL(p,"l0",L0);setL(p,"l1",L1);
        glBindVertexArray(vao);glDrawArrays(GL_TRIANGLES,0,F.size()*3);glBindVertexArray(0);
        fpsT+=dt;fr++;if(fpsT>=1.0){double fps=fr/fpsT;fr=0;fpsT=0;std::string n=(shM==0?"Gouraud":"Phong");std::string pr=persp?"Persp":"Ortho";std::string ttl="Part2 | "+n+" | "+pr+" | Mat:"+std::to_string(mI)+" | FPS:"+std::to_string((int)fps);glfwSetWindowTitle(w,ttl.c_str());}
        glfwSwapBuffers(w);glfwPollEvents();
    }
    glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);glDeleteProgram(pg);glDeleteProgram(pp);
    glfwDestroyWindow(w);glfwTerminate();return 0;
}
