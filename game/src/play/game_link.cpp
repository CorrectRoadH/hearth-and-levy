#include "game_link.hpp"
#include "council.hpp"
#include <sddl.h>
#include <stdexcept>

namespace battle::rts {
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
} // namespace battle::rts
