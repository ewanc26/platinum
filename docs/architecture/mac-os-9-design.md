# Mac OS 9 design principles for Platinum

Date: 2027-01-02. What Apple asked of an application of this era, and where
Platinum follows or breaks it. Nothing here was seen on Mac OS 9: "the app" below
means the source code.

## Sources and how to read this

- **[8]** *Mac OS 8 Human Interface Guidelines* (Apple, 1997), chapter numbers as
  on the [mirror](https://dev.os9.ca/techpubs/mac/HIGOS8Guide/thig-2.html).
- **[HIG]** *Macintosh Human Interface Guidelines* (Apple, 1992–96),
  [mirror](https://dev.os9.ca/techpubs/mac/HIGuidelines/HIGuidelines-2.html).

Statements marked **[8]** or **[HIG]** were read in those texts. Figures were not
looked at. **(inferred)** marks a judgement about Platinum or a point from general
knowledge of the platform, not from the sources. Apple published no separate
guidelines for Mac OS 9 that were consulted here; applying the Mac OS 8 ones is
(inferred).

## Principles that matter for Platinum

| Principle | Source | Platinum follows | Platinum breaks |
|---|---|---|---|
| Use Toolbox controls, windows and alerts wherever possible; where you cannot, use the Appearance Manager's colours, because the user chooses the appearance. "Appearance may change, but layout does not." | [8] ch. 2, Appearance Manager | Real windows, menus, scroll bars and TextEdit. No hard-coded palette. | Buttons, lists and panels are drawn with QuickDraw (#251). |
| A push button is a labelled rounded rectangle; 20 px high, 12 px apart and from the window edge. | [8] ch. 2–3 | Text labels. Rounded corners (fixed with this document). | Mostly 24 px high, 8 px apart, 10 px from the edge (#251). |
| A dialog has a default button, ringed, worked by Return and Enter. Escape and Command-period cancel. | [8] ch. 2 | The keys (ADR 0012). | No ring anywhere (#251). |
| One focus ring at a time, in the highlight colour; Tab and Shift-Tab move it. | [8] ch. 3 | Tab order and a visible focus. | The ring is a black inset rectangle. |
| Unavailable actions are dimmed, not removed. | [HIG] Perceived Stability | Menu items stay put. | Post and View items are never dimmed (#251). |
| Standard menus and commands mean the same in every application; Close closes the active window. | [HIG] Consistency, File Menu | File, Edit, View, Window, Help; Command-W, Q, N. | Close Window quit the app from most windows (fixed with this document). Cut, Copy and Paste are dead (#250). Several command keys do nothing (#245). |
| A list box has a white field, a two-pixel frame, arrow-key movement and type selection. | [8] ch. 2, List Boxes | Arrow keys. | Hand-drawn rows, no type selection. |
| A window header states what is in the window; a list view header heads its columns. | [8] ch. 2, Window Headers | | Neither; Notifications draws bare column words. |
| A placard is a small information panel, often left of a horizontal scroll bar. | [8] ch. 2, Placards | | Not used. |
| Acknowledge every action at once, say how long a wait is and how to get out. Use a progress indicator, or asynchronous arrows for background work. | [HIG] Feedback; [8] ch. 2 | Status sentences. | No wait indicator at all (#251). |
| Warn before irretrievable loss; too many alerts signal a design fault. | [HIG] Forgiveness | Delete and Block need a second choice; unsent posts are kept. | Arming is a status line, not an alert (inferred to be easy to miss); see #247. |
| Design against Chicago 12 metrics so any System font fits; Geneva 10 for the small font. | [8] ch. 2–3 | System font. | Fixed pixel columns; long text is clipped rather than measured per font. |
| Keep graphics simple; do not change what a standard item means. | [HIG] Aesthetic Integrity | Text-first, no icon toolbar. | |

A menu item that needs more input before it acts ends in an ellipsis (inferred
from platform convention and the app's other items); Add Muted Word now does.

## The two mock-up directions in this light

**A, "Correspondence"**: column headings, two-line ruled rows, the selected post
set out like a letter, a status bar along the bottom of every window.

- Column headings are a list view header, and right-aligned "From:" and "Sent:"
  labels are a layout [8] ch. 3 allows. Both are native.
- The full-width bottom bar is not: a placard is a *small* panel beside a scroll
  bar. The native place for "40 posts, signed in as …" is a **window header** at
  the top.
- Two-line rows are a custom list (inferred). [8] allows a custom list inside the
  standard list box frame, but arrow keys and selection are then ours to provide.

**B, compact list**: one line per post.

- Closest to a Finder list view (inferred), so the least to invent, and about 11
  posts fit where A shows 4.
- Most posts are cut off, so reading depends on the pane below. It has less
  character.

**Recommendation: A, with its bottom bar replaced by a window header**, built
from the list view header, window header and list box frame rather than look-alike
drawing. B's rows could follow as a View menu choice. Neither is built; the choice
is still open. The work in #250 and #251 is needed either way.
