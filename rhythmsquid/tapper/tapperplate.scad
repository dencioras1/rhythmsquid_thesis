$fn = 40;

difference(){
    union(){
cylinder(d=16,h=5);
cylinder(d=8,h=10);
        translate([0,0,5])cylinder(d1=12,d2=8,h=2);}
translate([0,0,4])cylinder(d=2.9,h=10);
}

module plate(){difference(){
hull(){
    cylinder(d=30,h=5);
    translate([-10,20,0])cylinder(d=20,h=5);
    translate([12,24,0])cylinder(d=24,h=5);
}
    cylinder(d=10,h=5);
    translate([-10,20,0])cylinder(d=10,h=5);
    translate([12,24,0])cylinder(d=14,h=5);
}
}