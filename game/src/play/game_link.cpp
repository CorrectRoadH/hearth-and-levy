#include "game_link.hpp"
#include "council.hpp"
#ifdef _WIN32
#include <sddl.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#endif
#include <format>
#include <stdexcept>

namespace battle::rts {
#ifdef _WIN32
GameLink::GameLink(bool enabled){
  if(!enabled)return;
  // Give the pipe's owner exclusive access and refuse remote pipe clients.
  PSECURITY_DESCRIPTOR acl{};
  if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(
      L"D:P(A;;GA;;;OW)",SDDL_REVISION_1,&acl,nullptr))
    throw std::runtime_error("Cannot secure the local game controller.");
  SECURITY_ATTRIBUTES access{sizeof(SECURITY_ATTRIBUTES),acl,FALSE};
  auto path=std::format(LR"(\\.\pipe\hearth-and-levy-{})",GetCurrentProcessId());
  pipe=CreateNamedPipeW(path.c_str(),PIPE_ACCESS_DUPLEX|FILE_FLAG_OVERLAPPED|
         FILE_FLAG_FIRST_PIPE_INSTANCE,PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|
         PIPE_REJECT_REMOTE_CLIENTS,1,65536,DWORD(request.size()),0,&access);
  LocalFree(acl);
  if(pipe==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot open the local game controller.");
  io.hEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
  if(!io.hEvent){
    CloseHandle(pipe);
    throw std::runtime_error("Cannot create the local game event.");
  }
}
GameLink::~GameLink(){
  if(pipe==INVALID_HANDLE_VALUE)return;
  if(pending){
    CancelIoEx(pipe,&io);
    DWORD bytes;
    GetOverlappedResult(pipe,&io,&bytes,TRUE);
  }
  CloseHandle(pipe);
  CloseHandle(io.hEvent);
}
void GameLink::reset(){
  DisconnectNamedPipe(pipe);
  pending=false;
  state=State::Connect;
}
void GameLink::poll(Council& council,iso_engine* engine){
  if(pipe==INVALID_HANDLE_VALUE)return;
  for(int transition=0;transition<5;transition++){
    DWORD bytes=0;
    if(pending){
      if(!GetOverlappedResult(pipe,&io,&bytes,FALSE)){
        if(GetLastError()==ERROR_IO_INCOMPLETE)return;
        reset();return;
      }
      pending=false;
    }else{
      ResetEvent(io.hEvent);
      BOOL ready=FALSE;
      switch(state){
        case State::Connect:
          ready=ConnectNamedPipe(pipe,&io);
          if(!ready&&GetLastError()==ERROR_PIPE_CONNECTED)ready=TRUE;
          break;
        case State::Read:case State::Close:
          ready=ReadFile(pipe,request.data(),DWORD(request.size()),&bytes,&io);
          break;
        case State::Write:
          ready=WriteFile(pipe,response.data(),DWORD(response.size()),&bytes,&io);
          break;
      }
      if(!ready){
        if(GetLastError()==ERROR_IO_PENDING)pending=true;
        else reset();
        return;
      }
    }
    switch(state){
      case State::Connect:state=State::Read;break;
      case State::Read:
        process(council,engine,bytes);
        state=State::Write;break;
      case State::Write:
        if(bytes!=response.size()){reset();return;}
        // The reader acknowledges receipt before the pipe disconnects.
        // Never FlushFileBuffers() on the render thread.
        state=State::Close;break;
      case State::Close:reset();return;
    }
  }
}
#else
GameLink::GameLink(bool enabled){
  if(!enabled)return;
  server=::socket(AF_UNIX,SOCK_STREAM,0);
  if(server<0)throw std::runtime_error("Cannot open the local game controller.");
  int flags=fcntl(server,F_GETFL,0);
  if(flags<0||fcntl(server,F_SETFL,flags|O_NONBLOCK)<0){
    ::close(server);server=-1;
    throw std::runtime_error("Cannot configure the local game controller.");
  }
  socketPath=std::format("/tmp/hearth-and-levy-{}.sock",getpid());
  ::unlink(socketPath.c_str());
  sockaddr_un addr{};
  addr.sun_family=AF_UNIX;
  std::strncpy(addr.sun_path,socketPath.c_str(),sizeof(addr.sun_path)-1);
  if(::bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0||::listen(server,1)<0){
    ::close(server);server=-1;::unlink(socketPath.c_str());
    throw std::runtime_error("Cannot bind the local game controller.");
  }
  ::chmod(socketPath.c_str(),0600);
}
GameLink::~GameLink(){
  if(client>=0)::close(client);
  if(server>=0)::close(server);
  if(!socketPath.empty())::unlink(socketPath.c_str());
}
void GameLink::reset(){
  if(client>=0){::close(client);client=-1;}
  written=0;
  state=State::Connect;
}
void GameLink::poll(Council& council,iso_engine* engine){
  if(server<0)return;
  for(int transition=0;transition<5;transition++){
    switch(state){
      case State::Connect:{
        int fd=::accept(server,nullptr,nullptr);
        if(fd<0)return;
        int flags=fcntl(fd,F_GETFL,0);
        if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0){::close(fd);return;}
#ifdef SO_NOSIGPIPE
        int yes=1;setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&yes,sizeof(yes));
#endif
        client=fd;written=0;state=State::Read;
        break;
      }
      case State::Read:{
        auto n=::recv(client,request.data(),request.size(),0);
        if(n<0){if(errno==EAGAIN||errno==EWOULDBLOCK)return;reset();return;}
        if(n==0){reset();return;}
        process(council,engine,size_t(n));
        written=0;state=State::Write;
        break;
      }
      case State::Write:{
        while(written<response.size()){
          auto n=::send(client,response.data()+written,response.size()-written,0);
          if(n<0){if(errno==EAGAIN||errno==EWOULDBLOCK)return;reset();return;}
          if(n==0){reset();return;}
          written+=size_t(n);
        }
        state=State::Close;
        break;
      }
      case State::Close:
        reset();return;
    }
  }
}
#endif
} // namespace battle::rts
