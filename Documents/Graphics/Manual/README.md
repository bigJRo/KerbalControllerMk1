![Kerbal Controller Mk1](../Social/README_Banner_1280x320.png)

# Manual cover and page art (vector)

The Technical Information Manual (KSC-MAN-0117) draws its cover and its running header/footer art
as full-page pictures behind the text: the cover in the first-page header, the header art (KASA
meatball and top rule, bottom rule and JCW logo) in the default header. These rebuild both as
vectors at US Letter, in units of 1/300 in (2550 × 3300), placed to match the original 300 dpi
JPGs (`word/media/image1.jpg`, `image2.jpg` up to Revision B):

- `TIM_Cover.ai` / `.svg`: frame (16-unit stroke), title and imprint lettering (traced from the
  cover, small-caps face outlined), KASA meatball, JCW logo (black lettering), KSP logo. Groups:
  `page`, `frame`, `text`, `kasa_meatball`, `jcw_logo`, `ksp_logo`.
- `TIM_Header.ai` / `.svg`: meatball at the top left, the two 4-unit rules (y 448 and 2908, x 300
  to 2250) and the JCW logo at the bottom left, on a transparent page.

Colours are the CMYK originals converted through their SWOP profile to sRGB: blue #2E3192, red
#DF2226 (meatball) / #EE0000 (KSP), black #231F20, grey #58595B. In the manual (from r23) each is
an SVG picture with a 300 dpi PNG fallback for Word versions without SVG support.

The meatball in these files was retraced smoother on 2026-12-05 (see `../Logos`); the manual
(Revision C, re-issued the same day at the same revision) embeds these files.
