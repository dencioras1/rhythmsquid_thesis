// luier
$fn=60;
difference(){
    cylinder(d=23,h=40);
    translate([0,0,2])cylinder(d=19,h=40);
    translate([-3,0,20])cube([6,30,22]);
    
    for(i=[135:30:430])rotate([0,0,i])translate([0,-1,25])cube([30,2,20]);
    
    difference(){
        translate([0,0,34])cylinder(d=30,h=3);
        translate([0,0,34])cylinder(d=22,h=3);
    }
}