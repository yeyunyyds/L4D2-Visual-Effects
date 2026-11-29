#pragma once
namespace visual::freecamera::textinput {
enum class Focus { Unknown, Other, Text };
// No guessed open/close keys. After a verified text focus, require release
// of all configured camera keys before admitting camera activity again.
struct Gate {
 bool blocked=false;
 bool update(bool enabled,Focus focus,bool held) noexcept {
  if(!enabled){blocked=false;return false;}
  if(focus==Focus::Text)blocked=true;
  else if(focus==Focus::Other&&!held)blocked=false;
  else if(focus==Focus::Unknown&&!held)blocked=false;
  return blocked;
 }
};
}
