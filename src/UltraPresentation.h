// Original standalone proof-navigation policy, not a Win32 implementation.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace ultra {
// The adapter must supply the actual physical page indices (1-based), in
// logical traversal order, not the page-number edit box value or PDF labels.
// For modes with non-contiguous visible sets use an explicit ordered layout
// adapter; do not feed a fictitious inclusive range to this reference class.
enum class Navigation { Rebase, Forward, Backward };
enum class Presentation { Unknown, Pending, Failed, FullQuality };
enum class Miss { None, Bypassed, NotPresented, RenderingPending, RenderingFailed };
struct View { int first=0, last=0; };
struct MissRange { int first, last; Miss reason; };
class PresentationLedger {
    struct Encounter { Presentation state=Presentation::Unknown; bool presented=false; };
    std::vector<Encounter> encounters_;
    std::vector<Miss> missed_;
    size_t missedCount_ = 0;
    void setMiss(int p, Miss reason) {
        if (missed_[p] == Miss::None && reason != Miss::None) ++missedCount_;
        if (missed_[p] != Miss::None && reason == Miss::None) --missedCount_;
        missed_[p] = reason;
    }
    View view_{};
    bool valid_=false;
    std::uint64_t epoch_=0;
    bool inside(int p,View v) const { return p>=v.first && p<=v.last; }
    void departed(int p) {
        if(inside(p,view_)) {
            const auto& e=encounters_[p];
            if(e.presented) return;
            setMiss(p, e.state==Presentation::Failed ? Miss::RenderingFailed :
                       e.state==Presentation::Pending ? Miss::RenderingPending : Miss::NotPresented);
        } else {
            // A single wheel/keyboard movement can cross a page without
            // ever selecting it as a paint target. Do not claim it was slow.
            // Preserve a more specific earlier reason if already recorded.
            if(missed_[p]==Miss::None) setMiss(p, Miss::Bypassed);
        }
    }
public:
    explicit PresentationLedger(int pages) {
        if(pages<1) throw std::invalid_argument("page count");
        encounters_.resize(static_cast<size_t>(pages)+1);
        missed_.resize(static_cast<size_t>(pages)+1,Miss::None);
    }
    int pageCount() const { return static_cast<int>(missed_.size()-1); }
    std::uint64_t epoch() const {return epoch_;}
    // Every geometry/navigation change creates a new paint receipt epoch.
    // Explicit seek, reload (new ledger), zoom/reflow/resize => Rebase.
    // Do not treat rendering callbacks, repaint, tab restore, or idle as nav.
    std::uint64_t navigate(View next, Navigation kind) {
        if(next.first<1 || next.last<next.first || next.last>pageCount())
            throw std::invalid_argument("invalid viewport");
        if(valid_) {
            if(kind==Navigation::Forward && next.first>view_.first)
                for(int p=view_.first;p<next.first;++p) departed(p);
            if(kind==Navigation::Backward && next.last<view_.last)
                for(int p=view_.last;p>next.last;--p) departed(p);
            // Preserve receipt evidence only for overlapping pages in a
            // sequential encounter; direct seeks/reflow reset that encounter.
            for(int p=view_.first;p<=view_.last;++p)
                if(kind==Navigation::Rebase || !inside(p,next)) encounters_[p]={};
        }
        for(int p=next.first;p<=next.last;++p)
            if(!valid_ || kind==Navigation::Rebase || !inside(p,view_)) encounters_[p]={};
        valid_=true; view_=next; return ++epoch_;
    }
    // Call on UI thread only after successful current-generation screen/canvas
    // presentation. FullQuality means all required visible tiles were actually
    // drawn, not merely that bitmap rendering completed or a cache entry exists.
    // 'meaningful' is a geometry criterion (not proof of user attention).
    bool receipt(std::uint64_t epoch,int page,Presentation s,bool meaningful=true) {
        if(!valid_ || epoch!=epoch_ || !inside(page,view_)) return false;
        auto& e=encounters_[page];
        if(s==Presentation::FullQuality && meaningful) {
            e.presented=true; e.state=s; setMiss(page, Miss::None);
        } else if(!e.presented && meaningful && s!=Presentation::FullQuality && s!=Presentation::Unknown) {
            // A tiny clip or stale buffer cannot establish useful presentation.
            e.state=s;
        }
        return true;
    }
    Miss reason(int p) const {
        if(p<1 || p>pageCount()) throw std::invalid_argument("page index");
        return missed_[p];
    }
    size_t count() const {return missedCount_;}
    std::vector<MissRange> ranges() const {
        std::vector<MissRange> out;
        for(int p=1;p<=pageCount();++p) {
            auto r=missed_[p]; if(r==Miss::None) continue;
            if(!out.empty() && out.back().last==p-1 && out.back().reason==r) out.back().last=p;
            else out.push_back({p,p,r});
        }
        return out;
    }
    // Explicit user acknowledgement, not an automatic timer or paint event.
    void acknowledge() {std::fill(missed_.begin(),missed_.end(),Miss::None); missedCount_ = 0;}
};
} // namespace ultra
