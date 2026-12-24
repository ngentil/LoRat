package app.lorat;

import java.awt.BasicStroke;
import java.awt.Color;
import java.awt.Font;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.geom.Ellipse2D;
import java.awt.geom.Line2D;
import java.awt.geom.Path2D;
import java.awt.image.BufferedImage;

/** Draws the pilot carrier's picture in every state. With a folder as its argument it saves them there, to look at. */
public class PilotArtTest {
    static BufferedImage draw(float w, long t, PilotArt.State s) {
        final float k = 2;
        BufferedImage im = new BufferedImage((int) (w * k), (int) (PilotArt.HEIGHT * k), BufferedImage.TYPE_INT_RGB);
        Graphics2D g = im.createGraphics();
        g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
        g.setColor(new Color(0x121214)); g.fillRect(0, 0, im.getWidth(), im.getHeight());
        g.scale(k, k);
        PilotArt.draw(new PilotArt.Pen() {
            public void line(float x1, float y1, float x2, float y2, float wide, int c) {
                g.setColor(new Color(c, true)); g.setStroke(new BasicStroke(wide, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER)); g.draw(new Line2D.Float(x1, y1, x2, y2));
            }
            public void circle(float x, float y, float r, float wide, int c) {
                g.setColor(new Color(c, true));
                Ellipse2D e = new Ellipse2D.Float(x - r, y - r, 2 * r, 2 * r);
                if (wide > 0) { g.setStroke(new BasicStroke(wide)); g.draw(e); } else g.fill(e);
            }
            public void shape(int c, float... xy) {
                Path2D p = new Path2D.Float();
                p.moveTo(xy[0], xy[1]);
                for (int i = 2; i < xy.length; i += 2) p.lineTo(xy[i], xy[i + 1]);
                p.closePath();
                g.setColor(new Color(c, true)); g.fill(p);
            }
            public void text(String s1, float x, float y, float size, int align, int c) {
                g.setColor(new Color(c, true)); g.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 1).deriveFont(size));
                float wide = (float) g.getFontMetrics().getStringBounds(s1, g).getWidth();
                g.drawString(s1, align < 0 ? x : align > 0 ? x - wide : x - wide / 2, y);
            }
        }, w, t, s);
        g.dispose();
        return im;
    }

    public static void main(String[] args) throws Exception {
        System.setProperty("java.awt.headless", "true");
        for (int doing = PilotArt.OFF; doing <= PilotArt.FOUND; doing++) {
            PilotArt.State s = new PilotArt.State();
            s.doing = doing; s.sendHz = 2425000000.0; s.listenHz = s.sendHz; s.wide = doing == PilotArt.LOOKING;
            if (doing == PilotArt.LOOKING) s.sentAgo = 300;
            if (doing >= PilotArt.FOLLOWING) { s.toneHz = s.sendHz + 24032; s.toneAgo = 200; s.listenHz = s.toneHz; }
            if (doing >= PilotArt.HANDSHAKE) s.partnerHz = s.toneHz;
            BufferedImage im = draw(330, 1000 + doing * 700, s);
            int green = 0;
            for (int x = 40; x < im.getWidth() - 40; x += 4) { Color c = new Color(im.getRGB(x, 246 * 2)); if (c.getGreen() > c.getRed() + 60) green++; }
            assert doing == PilotArt.OFF || green > 130 : doing + ": the carrier's line should go all the way across, " + green;
            if (args.length > 0) javax.imageio.ImageIO.write(im, "png", new java.io.File(args[0], "pilot" + doing + ".png"));
        }
        System.out.println("PilotArt ok");
    }
}
