$fn=80;

difference(){
cylinder(d1=32,d2=36,h=14);
   for(i=[0:90:360]){
      translate([12*sin(i+45),12*cos(i+45),0]){cylinder(d=3.3,h=15);cylinder(d1=6,d2=6,h=4.5);}
  }
  translate([-5.3,-18,5.5])cube([10.6,36,8.5]);
  translate([-18,-5.3,5.5])cube([36,10.6,8.5]);
   }