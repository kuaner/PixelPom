// PixelPom | JC3248W535 | one-piece desk case for MakerWorld and OpenSCAD
// Millimetres. Print flat back down, screen opening up. No external files.

/* [Display 屏幕] */
// 从竖直方向向后倾斜的角度，底座自动调整 | Backward tilt from vertical (degrees)
tilt_angle = 18; // [10:1:30]

/* [Speaker 喇叭] */
// 关闭时同时移除定位圈和出音孔 | Off removes both pocket and grille
speaker_shape = 1; // [0:Off 关闭, 1:Oval 椭圆, 2:Round 圆形, 3:Rectangle 矩形]
// 水平宽度，圆形填直径 | Width or round speaker diameter (mm)
speaker_width = 10; // [8:0.5:30]
// 竖向长度，圆形忽略 | Length, ignored for round speakers (mm)
speaker_length = 15; // [8:0.5:32]
// 喇叭厚度，调整内侧定位圈高度 | Thickness sets the retaining rim height (mm)
speaker_thickness = 3.5; // [2:0.1:8]
// 喇叭每侧预留的装配间隙 | Fit clearance per side (mm)
speaker_clearance = 0.2; // [0.1:0.05:0.5]

/* [Rubber feet 防滑垫] */
// 选择底面凹槽数量与形状 | Pocket layout on the underside
pad_layout = 2; // [0:Off 关闭, 1:Two oval 两片椭圆, 2:Three oval 三片椭圆, 3:Two rectangular 两片矩形, 4:Three rectangular 三片矩形, 5:Four round 四角圆垫]
// 单片宽度，四角圆垫填直径 | Width or round foot diameter (mm)
pad_width = 9.8; // [5:0.1:14]
// 前后方向长度，圆垫忽略 | Length front to back, ignored for round feet (mm)
pad_length = 23.8; // [6:0.1:32]
// 凹槽深度，应小于脚垫厚度 | Recess depth, less than pad thickness (mm)
pad_depth = 1; // [0.2:0.1:1.6]
// 左右最外侧两片的中心距 | Centre spacing between left and right feet (mm)
pad_spacing = 60; // [40:1:64]
// 脚垫每侧预留的装配间隙 | Fit clearance per side (mm)
pad_clearance = 0.2; // [0:0.05:0.5]

/* [Hidden] */
// Board space: origin at the mounting pattern centre. Viewed from the front,
// X is right, Y is up and Z is towards you. The board rotates about X.
$fn = 48;
width = 95;
half_h = 31.5;
edge_r = 3.1;
wall = 2;
bevel = 0.4;
boss_x = 42.25;
boss_y = 26.25;
usb_x = -34.55;
usb_y = 5.5;
eps = 0.02;
c = cos(tilt_angle);
s = sin(tilt_angle);
t = tan(tilt_angle);

round_feet = pad_layout == 5;
foot_w = pad_width + 2*pad_clearance;
foot_l = round_feet ? foot_w : pad_length + 2*pad_clearance;
// Keep 2 mm between round pockets and 1.5 mm at each end of the base.
foot_run = pad_layout == 0 ? 0 : (round_feet ? 2*foot_w + 2 : foot_l) + 3;
screen_top = half_h*c;
toe = half_h*s + 6;
back = min(-half_h*s - 9.5*c, toe - foot_run);
// Lowest point of a tilted 5.2 mm screwdriver bore at the rear plane.
// Lower the desk surface at steeper angles, keeping at least 2 mm below it.
floor_y = min(-screen_top - 8.5, (-boss_y - 2.6)/c + back*t - 2);
cut_start = (back - half_h*s)/c - 4;

round_speaker = speaker_shape == 2;
sp_w = speaker_width + 2*speaker_clearance;
sp_h = (round_speaker ? speaker_width : speaker_length) + 2*speaker_clearance;
// A small fillet clears the square corners of a rectangular driver.
sp_r = speaker_shape == 3 ? 0.2 + speaker_clearance :
       round_speaker ? sp_w/2 : min(sp_w,sp_h)/2-0.01;
// Keep a wide driver clear of the USB-C duct. Anchor its lower end by Speak.
sp_x = max(-14, -26 + sp_w/2);
sp_y = -23.9*c - 2*s + sp_h/2 - speaker_clearance;
seat_z = back + wall - 0.8;
rim_z = seat_z + speaker_thickness + 0.5;

module board() {
    rotate([-tilt_angle,0,0]) children();
}

module extrude_between(z0,z1) {
    translate([0,0,z0]) linear_extrude(height=z1-z0, convexity=8) children();
}

// Handles circles and capsules as well as ordinary rounded rectangles.
module rounded(w,h,r) {
    if (r == 0) square([w,h],center=true);
    else if (w == h && r == w/2) circle(r=r);
    else hull() for (i=[-1,1], j=[-1,1])
        translate([i*(w/2-r), j*(h/2-r)]) circle(r=r);
}

module at_posts() {
    for (i=[-1,1], j=[-1,1]) translate([i*boss_x,j*boss_y]) children();
}

module screen_outline() {
    translate([0,-20]) rounded(width,2*half_h+40,edge_r);
}

// XZ footprint. The rear corners start with a 45-degree bevel, tangent to
// the radius above it. Explicit arcs avoid a face-to-face butt joint at Z=0.4.
module footprint() {
    cx = width/2-edge_r;
    cz = back+bevel+edge_r*cos(45);
    side = concat(
        [[cx+edge_r*cos(45)-bevel-0.1, back-0.1]],
        [for (a=[-45:7.5:0]) [cx+edge_r*cos(a),cz+edge_r*sin(a)]],
        [for (a=[0:7.5:90]) [cx+edge_r*cos(a),toe-edge_r+edge_r*sin(a)]]
    );
    polygon(concat(side, [for (i=[len(side)-1:-1:0]) [-side[i].x,side[i].y]]));
}

// Clip only the top edge of the rear face. Projecting the board rim onto
// the rear plane preserves the rounded corners as the screen tilts.
module top_bevel() {
    // Stagger matching edges by 5 microns to avoid degenerate STL triangles.
    overlap = 0.005;
    translate([0,(back+bevel)*t,0]) hull() {
        extrude_between(back,back+eps)
            offset(delta=-bevel+overlap) scale([1,1/c]) screen_outline();
        extrude_between(back+bevel+5,toe+1)
            offset(delta=5+overlap) scale([1,1/c]) screen_outline();
    }
}

module outer_shell() {
    intersection() {
        // Side profile in the Z,Y plane. Leave a ledge under the screen.
        rotate([0,-90,0]) linear_extrude(height=width+1,center=true)
            polygon([[back-0.1,floor_y+bevel+0.1], [back+bevel,floor_y], [toe,floor_y],
                     [toe,floor_y+2.5], [half_h*s,-screen_top],
                     [-half_h*s-t,screen_top+1], [back-0.1,screen_top+1]]);
        rotate([90,0,0]) linear_extrude(height=160,center=true) footprint();
        board() extrude_between(-70,35) screen_outline();
        top_bevel();
    }
}

module cavity() {
    intersection() {
        // Leave a continuous rear wall and a 4 mm floor under the interior.
        translate([-width/2,floor_y+4,back+wall]) cube([width,100,80]);
        board() extrude_between(-70,2) difference() {
            rounded(width-2*wall,2*half_h-2*wall,1.5);
            at_posts() circle(d=8,$fn=64);
            for (i=[-1,1], j=[-1,1])
                translate([i*(boss_x+2.5), j*(boss_y+2.5)]) square(5,center=true);
        }
    }
}

module mounts() {
    board() at_posts() {
        translate([0,0,-5]) cylinder(h=7,d=5.8);
        translate([0,0,-8.1]) cylinder(h=3.6,d=2.3,$fn=36);
        translate([0,0,-9.06]) cylinder(h=1.47,d1=5.2,d2=2.3,$fn=40);
        translate([0,0,cut_start]) cylinder(h=-9.04-cut_start,d=5.2,$fn=40);
    }
}

module usb_profile() {
    translate([usb_x,usb_y]) rounded(8,14.5,2.2);
}

module usb_cut() {
    board() extrude_between(cut_start,-1) usb_profile();
    // At every layer the centre moves by tan(tilt). Limit the steepest
    // side of the entry bevel to 45 degrees, even with an angled tunnel.
    lip = 0.4;
    end_z = back + lip/(1-t);
    hull() {
        translate([0,back*t,0]) extrude_between(back-eps,back)
            offset(delta=lip) scale([1,1/c]) usb_profile();
        translate([0,end_z*t,0]) extrude_between(end_z-eps,end_z)
            scale([1,1/c]) usb_profile();
    }
}

module speaker_rim() {
    translate([sp_x,sp_y,0]) extrude_between(back+wall-eps,rim_z)
        rounded(sp_w+3,sp_h+3,sp_r+1.5);
}

module speaker_cut() {
    translate([sp_x,sp_y,0]) {
        extrude_between(seat_z,rim_z+eps) rounded(sp_w,sp_h,sp_r);
        // Test each centre against the inset shape. A full hole plus 1 mm
        // of material fits inside the pocket, including around the corners.
        pitch = max(2.2, min(sp_w,sp_h)/8);
        hole_r = 0.65;
        rows = ceil(sp_h/(pitch*sqrt(3)));
        cols = ceil(sp_w/(2*pitch));
        extrude_between(back-eps,seat_z+eps)
            for (i=[-rows:rows],j=[-cols:cols]) {
                x = (j + (abs(i)%2)/2)*pitch;
                y = i*pitch*0.866;
                dx = abs(x)-sp_w/2+sp_r;
                dy = abs(y)-sp_h/2+sp_r;
                distance = norm([max(dx,0),max(dy,0)]) + min(max(dx,dy),0) - sp_r;
                if (distance <= -1-hole_r) translate([x,y]) circle(r=hole_r,$fn=24);
            }
    }
}

module pad_pockets() {
    three = pad_layout == 2 || pad_layout == 4;
    xs = three ? [-pad_spacing/2,0,pad_spacing/2] : [-pad_spacing/2,pad_spacing/2];
    zs = round_feet ? [back+1.5+foot_w/2,toe-1.5-foot_w/2] : [(back+toe)/2];
    r = pad_layout == 3 || pad_layout == 4 ? 2*pad_clearance :
        round_feet ? foot_w/2 : min(foot_w,foot_l)/2-0.01;
    for (px=xs,pz=zs) translate([px,floor_y+pad_depth,pz]) rotate([90,0,0])
        linear_extrude(height=pad_depth+eps) rounded(foot_w,foot_l,r);
}

module desk_case() {
    difference() {
        union() {
            difference() {
                outer_shell();
                difference() {
                    // Preserve the USB-C duct when hollowing the case.
                    cavity();
                    board() extrude_between(cut_start,-7)
                        translate([usb_x,usb_y]) rounded(10.4,16.9,3.4);
                }
            }
            if (speaker_shape != 0) speaker_rim();
        }
        mounts();
        usb_cut();
        board() {
            // microSD notch and the common BOOT / RST slot.
            translate([8.5,half_h-wall/2,-0.75]) cube([18.4,wall+2.5,3.5],center=true);
            extrude_between(cut_start,1) translate([34.55,-17.9])
                rounded(6.5,3,0.75,$fn=52);
        }
        if (speaker_shape != 0) speaker_cut();
        if (pad_layout != 0) pad_pockets();
    }
}

// Also protect command-line users who bypass the Customizer's slider limits.
assert(tilt_angle >= 10 && tilt_angle <= 30, "Tilt must be between 10 and 30 degrees");
assert(speaker_shape == 0 || (sp_w >= 8 && sp_w <= 31 && sp_h >= 8 && sp_h <= 33
       && speaker_thickness >= 2 && speaker_thickness <= 8
       && (sp_y + sp_h/2 + 1.5)*s + rim_z*c < -2.5), "Check speaker dimensions");
assert(pad_layout == 0 || (foot_w >= 5 && foot_w <= 15 && foot_l >= 5 && foot_l <= 33
       && pad_spacing >= 40 && pad_spacing <= 64 && pad_depth > 0 && pad_depth <= 1.6),
       "Check foot dimensions and spacing");
translate([0,-(floor_y+screen_top)/2,-back]) desk_case();
